<!--
生成元: agree-before-implement スキル
文書種別: 検討用 Markdown (discussion)
最終更新日時: 2026-12-05 11:57:57 JST
最終更新エージェント: claude code (Fable 5.2) / セッション ID: session_01KJc53R2XfgT46ezF35ydEq
稼働 OS: Linux (WSL)
上流文書: `261205-service-dispatcher-testfw-mock-overview.md` (全体管理文書)。削除されている場合があります。
下流文書: `261205-service-dispatcher-testfw-mock-lightadr.md` (簡易 ADR)、`261205-service-dispatcher-testfw-mock-design.md` (最終仕様)、`261205-service-dispatcher-testfw-mock-backlog.md` (残課題一覧)。未作成の場合や、削除されている場合があります。
再開手順: このファイルを開いたエージェントは、作業の前に agree-before-implement スキルを読み込んでください。ユーザーが編集した最新版を読み直し、上流文書の全体管理文書が存在する場合は、その再開手順に従って作業 WBS の `← **CURRENT**` の項目から再開します。存在しない場合は、各 Q の **Status** から未回答と未解決の Q を特定し、扱いをユーザーに確認してください。この文書には Q&A の本文だけを置き、新しい Q は末尾へ追記します。作業 WBS、質問一覧、観点別の確認などの管理情報をこの文書へ追加しないでください。最終更新エージェントのセッション情報や稼働 OS・最終更新日時が参照可能であれば再開時のコンテキストや環境差分の把握に利用し、別エージェントや別環境・別 OS からの引き継ぎ、担当変更によりセッションが見つからない場合も異常とせず、文書の記載から継続してください。
-->

# 261205 サービス ディスパッチャーの mock 統一 検討

ファイル名: `261205-service-dispatcher-testfw-mock-discussion.md`

## 明確化のための確認項目

### Q-001 確認を追加する範囲

**Status**

解決済み

**Question**

`StartServiceCtrlDispatcherW` の自前の fake を testfw の mock へ置き換える際に、テストの確認をどこまで追加しますか。

**Context**

- **経緯と背景**: 対策元の BL-003 は、`serviceApiTest` が `StartServiceCtrlDispatcherW` を自前の fake へ差し替えており、「外部関数 (OS の API) の mock は testfw で用意する」という方針に合っていないという課題です。2026-12-05 の作業ツリー (cplat 797d22a3、testfw 7d70776) で確かめた現状は次のとおりです。
- **自前の fake** (`app/cplat/test/src/libcplatTest/win32/serviceApiTest/`):
    - `service_api_fake.h` が、`#define StartServiceCtrlDispatcherW fake_StartServiceCtrlDispatcherW` で置き換えます。`makepart.mk` が、Windows の `CFLAGS` と `CXXFLAGS` の両方に `/FIservice_api_fake.h` (強制インクルード) を指定しています。
    - `serviceApiTest.cc` の 69〜76 行目の fake は、呼び出し回数、先頭の要素のサービス名と関数ポインター、2 番目の要素が終端であることを記録し、常に `TRUE` を返します。

      ```cpp
      extern "C" BOOL fake_StartServiceCtrlDispatcherW(const SERVICE_TABLE_ENTRYW *table)
      {
          ++s_dispatch_calls;
          s_service_name = table[0].lpServiceName;
          s_service_proc = table[0].lpServiceProc;
          s_terminated = table[1].lpServiceName == nullptr && table[1].lpServiceProc == nullptr;
          return TRUE;
      }
      ```

- **testfw の側**: `framework/testfw/include/mock_windows.h` には、`SetServiceStatus` と `ChangeServiceConfig2W` の mock があり (宣言、置換マクロ、real delegate、`MOCK_METHOD`)、`StartServiceCtrlDispatcherW` の mock はありません。同じテストの `ChangeServiceConfig2W` は、すでに testfw の mock へ置き換え済みで (cplat 09eb0cf0)、`SetUp()` の `ON_CALL` から記録用の関数 `record_change_service_config2w()` を呼ぶ形です。今回の置き換えも、同じ形にします。
- **既存の確認**: ディスパッチャーに関するテストは 3 件です。
    - `ConvertsServiceTable`: 1 要素と終端のテーブルで、名前の UTF-16 への変換、関数ポインター、終端、呼び出し回数を確かめます。
    - `RejectsNullServiceTable`: NULL のテーブルで、`FALSE` と `ERROR_INVALID_PARAMETER`、W 版を呼ばないことを確かめます。
    - `RealDelegateRejectsNullTable`: real delegate に NULL を渡した場合を確かめます。
- **確かめていない動作**: 製品の `StartServiceCtrlDispatcherU()` (`app/cplat/prod/libsrc/cplat/win32/service_api.c` の 218〜282 行目) は、W 版の戻り値をそのまま返し、変換したテーブルの解放では直前のエラー (LastError) を保ちます。W 版が `FALSE` を返した場合の戻り値と LastError の伝播、および 2 要素以上のテーブルの変換は、どのテストも確かめていません。自前の fake は常に `TRUE` を返すため、現在の構成では失敗を作れません。testfw の mock へ置き換えると、`ON_CALL` や `EXPECT_CALL` で戻り値と LastError を指定できるようになります。
- 製品は、W 版の呼び出しの後に変換したテーブルを解放します。このため、記録用の関数は、呼び出しの中で名前と関数ポインターを複製します (どの案でも共通です)。
- **各案の違い**:
    - 案 A: 置き換えだけを行い、既存の 3 件の確認を保ちます。テストの件数は変わりません。
    - 案 B: 案 A に加え、W 版が `FALSE` と LastError (例: `ERROR_FAILED_SERVICE_CONTROLLER_CONNECT`) を返した場合に、`StartServiceCtrlDispatcherU()` が同じ戻り値と LastError を返すことを確かめるテストを 1 件加えます。
    - 案 C: 案 B に加え、2 要素以上のテーブルで、すべての要素の名前と関数ポインターが変換されることを確かめるテストを 1 件加えます。

**Answer**

選択方式: 単一選択

- [ ] A: 置き換えだけを行い、既存の確認を保つ。
- [x] B: (推奨) 案 A に加え、`FALSE` と LastError の伝播の確認を加える。
- [ ] C: 案 B に加え、複数の要素のテーブルの確認も加える。
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-05 11:55:23 JST

**Assessment**

選択は B (推奨) です。未解決事項はなく、解決済みとします。

**History**

- 2026-12-05 11:55: 回答 (B)。解決済み。

**Recommendation**

推奨: B  
優先した基準: 置き換えで新たに確かめられるようになる経路の確認を優先し、次に、変更量の抑制を優先しました。  
理由: 失敗の伝播は、mock への置き換えで初めて作れる条件で、解放の処理が LastError を保つという製品の作りを直接確かめられます。上位の `service_windows.c` は、この関数の失敗の LastError をログに出すため、伝播が崩れると診断に影響します。複数の要素の変換 (案 C) は、cplat のサービス基盤が 1 要素のテーブルだけを渡す現状では優先度が下がりますが、公開 API としての保証を広げたい場合は案 C です。

### Q-002 実装と Windows の検証の担当

**Status**

解決済み

**Question**

Windows 専用のコードであるこの変更の実装と Windows/MSVC での検証を、どの担当と方法で進めますか。

**Context**

- **経緯と背景**: 変更するコードは、testfw の `mock_windows` (`#ifdef _WIN32` の中) と、cplat の `serviceApiTest` (`#if defined(PLATFORM_WINDOWS)` の中) です。Linux (WSL) では、コンパイルも実行もされません。Linux 側のエージェントが確かめられるのは、Linux のビルドに影響がないことだけです。置換マクロの重なり (警告 C4005)、C リンケージ、`Advapi32.lib` のリンク、シグネチャの不一致は、MSVC でビルドしないと検出できません。
- Windows で使える手段は 2 つです。
    - Windows 側のセッション: 局所ビルドと `serviceApiTest`、`serviceWindowsTest` の実行を、短い往復で行えます。現在は、案件 261204-managed-system (cplat の `process.c` など) を担当しています。この案件とファイルは重なりませんが、同じ作業ツリーで make を並行して実行できないため、時期の調整が要ります。
    - CI: Windows のジョブは 1 回に 3〜4 時間かかります。コンパイル エラーが出るたびに、同じ時間の往復が生じます。
- 管理者権限、サービスの登録、実際のサービス制御マネージャーへの接続は、どの案でも要りません (mock が呼び出しを受けるため)。
- **各案の違い**:
    - 案 A: Linux 側のエージェントが実装し、CI だけで Windows を確かめます。Windows 側のセッションに依存せずに自走できますが、MSVC で一度もビルドしていないコードを push することになり、CI の往復が増える可能性があります。
    - 案 B: Linux 側のエージェントが実装し、push の前に、Windows 側のセッションへ局所ビルドと 2 つのテストの実行を依頼します。依頼の時期は、案件 261204-managed-system の作業の区切りに合わせます。
    - 案 C: 実装と検証の両方を、Windows 側のセッションが行います。案件 261204-managed-system の完了後、または区切りで着手します。Linux 側のエージェントは、Linux の回帰の確認だけを行います。

**Answer**

選択方式: 単一選択

- [ ] A: Linux 側のエージェントが実装し、CI だけで Windows を確かめる。
- [x] B: (推奨) Linux 側のエージェントが実装し、push の前に Windows 側のセッションへ局所検証を依頼する。
- [ ] C: 実装と検証の両方を Windows 側のセッションが行う。
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-05 11:55:23 JST

**Assessment**

選択は B (推奨) です。Windows 側のセッションの確認は、案件 261204-managed-system の Windows の確認と時期を合わせて依頼します。未解決事項はなく、解決済みとします。

**History**

- 2026-12-05 11:55: 回答 (B)。解決済み。

**Recommendation**

推奨: B  
優先した基準: CI の往復の回数を抑えることと、案件 261204-managed-system の進行を止めないことを優先しました。  
理由: 変更は既存の `ChangeServiceConfig2W` の mock と同じ形で、Linux 側でも既存の実装を手本に書けます。一方、MSVC でしか検出できない誤りがあるため、push の前の局所ビルドが 1 回あると、3〜4 時間の CI の往復を避けられます。Windows 側のセッションの負荷を増やしたくない場合は案 A、実装の往復も Windows 側に寄せたい場合は案 C です。
