#pragma once

#include <cstdint>
/*
    App クラスはアプリケーション全体のライフサイクル管理を担う。

    このサンプルで最重要なのは、
    「起動」より「安全な終了」である。

    run() の責務は以下。

    1. logger 初期化
    2. SIGTERM 制御開始
    3. 各ワーカースレッド起動
    4. SIGTERM待機
    5. 停止通知
    6. 全スレッド join
    7. logger shutdown
    8. プロセス終了

    この順番が崩れると危険。

    例:
    logger shutdown → worker生存中

    この場合、worker が spdlog::info() を呼んだ瞬間に
    解放済み logger へアクセスしクラッシュしうる。
*/

class App
{
public:
    int run();
    int create_server_fd(uint16_t port);
};
