#pragma once

/*
    logger 名前空間

    spdlog の生成と破棄を一箇所へ集約する。

    直接 main や worker 内で logger を生成し始めると、

    - 二重初期化
    - shutdown順序不整合
    - 設定の分散

    が起こりやすい。
*/

namespace logger
{
    void init();
    void shutdown();
}
