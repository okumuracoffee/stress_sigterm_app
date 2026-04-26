#include "app.hpp"

/*
    main は薄く保つ。

    初期化やスレッド制御を main に詰め込むと、
    見通しが悪くなり保守不能になる。

    main は App 起動だけにするのが健全。
*/

int main()
{
    App app;
    return app.run();
}
