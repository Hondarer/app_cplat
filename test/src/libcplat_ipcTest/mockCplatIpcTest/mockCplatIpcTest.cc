#include <testfw.h>
#include <mock_cplat_ipc.h>

TEST(mockCplatIpcTest, delegates_without_mock)
{
    // Arrange
    cplat_ipc_endpoint endpoint = {};
    endpoint.target_name = "mock-ipc"; // [状態] - 既定の通信方式で宛先名を指定する。
    cplat_ipc_server *server = nullptr;

    // Pre-Assert

    // Act
    // [手順] - 既定のオプションで cplat_ipc_server_create() を呼び出す。
    int rc = cplat_ipc_server_create(&endpoint, nullptr, &server, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);    // [確認_正常系] - 実関数が成功を返すこと。
    EXPECT_NE(nullptr, server); // [確認_正常系] - サーバー ハンドルを取得できること。

    // Cleanup
    cplat_ipc_server_dispose(server);
}

TEST(mockCplatIpcTest, delegates_with_default_action)
{
    // Arrange
    NiceMock<Mock_cplat_ipc> mock; // [状態] - 既定動作の mock を登録する。
    cplat_ipc_endpoint endpoint = {};
    endpoint.target_name = "mock-ipc"; // [状態] - 既定の通信方式で宛先名を指定する。
    cplat_ipc_server *server = nullptr;

    // Pre-Assert

    // Act
    // [手順] - 既定のオプションで cplat_ipc_server_create() を呼び出す。
    int rc = cplat_ipc_server_create(&endpoint, nullptr, &server, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);    // [確認_正常系] - 実関数が成功を返すこと。
    EXPECT_NE(nullptr, server); // [確認_正常系] - サーバー ハンドルを取得できること。

    // Cleanup
    cplat_ipc_server_dispose(server);
}

TEST(mockCplatIpcTest, overrides_creation_and_disposal)
{
    // Arrange
    NiceMock<Mock_cplat_ipc> mock;
    cplat_ipc_endpoint endpoint = {};
    endpoint.target_name = "mock-ipc"; // [状態] - 実関数で作成できる宛先名を指定する。
    cplat_ipc_server *server = nullptr;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - 指定した宛先と出力先で作成関数が 1 回呼ばれること。
    // [Pre-Assert手順] - 実関数へ委譲せず CPLAT_ERR_BUSY を返す。
    EXPECT_CALL(mock, cplat_ipc_server_create(&endpoint, nullptr, &server, nullptr)).WillOnce(Return(CPLAT_ERR_BUSY));

    // [Pre-Assert確認_正常系] - 空のハンドルで破棄関数が 1 回呼ばれること。
    // [Pre-Assert手順] - 実関数へ委譲せずに戻る。
    EXPECT_CALL(mock, cplat_ipc_server_dispose(nullptr)).WillOnce(Return());

    // Act
    // [手順] - 作成関数を呼び出し、出力されたハンドルを破棄関数へ渡す。
    int rc = cplat_ipc_server_create(&endpoint, nullptr, &server, nullptr);
    cplat_ipc_server_dispose(server);

    // Assert
    EXPECT_EQ(CPLAT_ERR_BUSY, rc); // [確認_正常系] - 指定した結果が返ること。
    EXPECT_EQ(nullptr, server);    // [確認_正常系] - ハンドルが作成されないこと。
}
