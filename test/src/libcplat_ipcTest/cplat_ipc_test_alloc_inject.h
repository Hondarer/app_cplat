/**
 *  @file           cplat_ipc_test_alloc_inject.h
 *  @brief          IPC のテストが共有する、確保の失敗の注入と解放の記録の補助関数を提供します。
 */

#ifndef CPLAT_IPC_TEST_ALLOC_INJECT_H
#define CPLAT_IPC_TEST_ALLOC_INJECT_H

#include <testfw.h>
#include <mock_cplat.h>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <mutex>
#include <vector>

/*
 * 補助関数は、mock_cplat の呼び出し元の情報を受け取る確保の関数 (cplat_<関数>_caller) に期待値を設定する。
 * テスト対象のソースを MOCK_CPLAT_ENABLE_CALLER の定義のもとでコンパイルし、確保の呼び出しを
 * mock_cplat_<関数>_caller へ置き換えたテストで使う。
 */

// 委譲した確保が返したポインターと、まだ解放されていないポインターと、解放されたポインターを記録する。
// 解放は、対象の外の確保 (別の関数や別のサーバー) の解放でも呼ばれ、解放の後に同じアドレスが再び確保される。
// このため、live には解放の回数を数えず、記録した確保のうち未解放のものだけを残す。
struct AllocationRecord
{
    std::mutex mutex;
    std::vector<void *> allocated;
    std::vector<void *> live;
    std::vector<void *> freed;

    // 指定したポインターが解放に渡された回数を返す。
    size_t freed_count(const void *ptr)
    {
        std::lock_guard<std::mutex> lock(mutex);

        return static_cast<size_t>(std::count(freed.begin(), freed.end(), ptr));
    }
};

// cplat_free を、渡されたポインターを記録してから実体へ委ねる動作にする。
inline void record_free(testing::NiceMock<Mock_cplat> &mock_cplat, AllocationRecord &record)
{
    ON_CALL(mock_cplat, cplat_free_caller(testing::_, testing::_, testing::_, testing::_))
        .WillByDefault(testing::Invoke(
            [&record](const char *, int, const char *, void *ptr)
            {
                {
                    std::lock_guard<std::mutex> lock(record.mutex);
                    const auto it = std::find(record.live.begin(), record.live.end(), ptr);
                    if (it != record.live.end())
                    {
                        record.live.erase(it);
                    }
                    record.freed.push_back(ptr);
                }

                delegate_real_cplat_free(ptr);
            }));
}

// 指定した関数の中の nth 回目 (1 始まり) の cplat_calloc だけを失敗させ、それ以外は実体へ委ねて結果を記録する。
// cplat_free は、実体へ委ねる前に渡されたポインターを記録する。
inline void fail_nth_calloc(testing::NiceMock<Mock_cplat> &mock_cplat, const char *func, int nth,
                            AllocationRecord &record)
{
    auto count = std::make_shared<size_t>(0U);
    const size_t target = static_cast<size_t>(nth);

    // 対象の関数以外の cplat_calloc は、既定の動作 (実体への委譲) のまま何回でも許す。
    EXPECT_CALL(mock_cplat, cplat_calloc_caller(testing::_, testing::_, testing::_, testing::_, testing::_))
        .Times(testing::AnyNumber());
    EXPECT_CALL(mock_cplat, cplat_calloc_caller(testing::_, testing::_, testing::StrEq(func), testing::_, testing::_))
        .Times(testing::AtLeast(nth))
        .WillRepeatedly(testing::Invoke(
            [count, &record, target](const char *, int, const char *, size_t elem_count, size_t size) -> void *
            {
                *count += 1;
                if (*count == target)
                {
                    return nullptr;
                }

                void *ptr = delegate_real_cplat_calloc(elem_count, size);
                std::lock_guard<std::mutex> lock(record.mutex);
                record.allocated.push_back(ptr);
                record.live.push_back(ptr);
                return ptr;
            }));
    record_free(mock_cplat, record);
}

// 指定した関数の中の nth 回目 (1 始まり) の cplat_malloc だけを失敗させ、それ以外は実体へ委ねて結果を記録する。
// cplat_free は、実体へ委ねる前に渡されたポインターを記録する。
inline void fail_nth_malloc(testing::NiceMock<Mock_cplat> &mock_cplat, const char *func, int nth,
                            AllocationRecord &record)
{
    auto count = std::make_shared<size_t>(0U);
    const size_t target = static_cast<size_t>(nth);

    // 対象の関数以外の cplat_malloc は、既定の動作 (実体への委譲) のまま何回でも許す。
    EXPECT_CALL(mock_cplat, cplat_malloc_caller(testing::_, testing::_, testing::_, testing::_))
        .Times(testing::AnyNumber());
    EXPECT_CALL(mock_cplat, cplat_malloc_caller(testing::_, testing::_, testing::StrEq(func), testing::_))
        .Times(testing::AtLeast(nth))
        .WillRepeatedly(testing::Invoke(
            [count, &record, target](const char *, int, const char *, size_t size) -> void *
            {
                *count += 1;
                if (*count == target)
                {
                    return nullptr;
                }

                void *ptr = delegate_real_cplat_malloc(size);
                std::lock_guard<std::mutex> lock(record.mutex);
                record.allocated.push_back(ptr);
                record.live.push_back(ptr);
                return ptr;
            }));
    record_free(mock_cplat, record);
}

// 委譲した確保のすべてが解放に渡されたかを返す。
// 同じポインターの 2 回目の解放は、実体の解放が異常として検出する。
inline bool all_allocations_freed_once(AllocationRecord &record)
{
    std::lock_guard<std::mutex> lock(record.mutex);

    return record.live.empty();
}

#endif /* CPLAT_IPC_TEST_ALLOC_INJECT_H */
