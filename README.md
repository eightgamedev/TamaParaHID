# Ubuntu 用 Siv3D アプリケーションテンプレート

このプロジェクトでは、OpenSiv3D を Git サブモジュールとして管理します。
再利用する部品や、単体では実行しない関数は `src/` に置きます。
実際に起動して動作を確認するプログラムは `functional_test/` に置きます。
SDK は `external/OpenSiv3D` の Git サブモジュールから共有します。

## src と functional_test の使い分け

- `src/`: 他のプログラムから呼び出す関数、クラス、共通処理を置きます。
    ここに置くファイルは、通常は単体で実行しません。
- `functional_test/`: `src/` の部品を組み合わせ、実際に起動して動作を確認する
    プログラムを置きます。画面表示、手動確認、機能の組み合わせテストなどが対象です。
- `build/`: CMake が生成するビルドファイルと実行ファイルを置きます。直接編集しません。

## セットアップ

Ubuntu で初回に必要なパッケージをインストールします（sudo 権限が必要です）。
パッケージのバージョンは Ubuntu のリポジトリに依存します。
Ubuntu 24.04 の Node.js 18 で Paramix Studio の単体テストを実行する場合は、
`node --experimental-global-webcrypto external/Paramix-Studio/test/unit_test.js` を使います。

```bash
./scripts/install_dependensies.sh
```

```bash
git submodule update --init --recursive
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
```

Siv3D が `resources` ディレクトリを見つけられるように、ビルド後の実行ファイルを
起動します。

```bash
./build/bin/siv3d_app
```

## src に部品を追加する

実行しない関数やクラスは `src/` に追加します。例えば `src/hello.cpp` と
`src/hello.h` のように、実装とヘッダーファイルを配置します。
`.cpp` ファイルは `src/CMakeLists.txt` の `app_components` に1行追加します。
ライブラリのリンク設定や include 設定をファイルごとに書く必要はありません。

```cmake
add_library(app_components STATIC
    hello/hello.cpp
    camera/camera.cpp
)
```

実行するプログラムからはヘッダーファイルを `#include` して利用します。
`app_components` は、このアプリで複数の実行プログラムから再利用する部品をまとめる
ライブラリです。機能テストでは `add_default_build()` が自動的にリンクします。

`src/` のファイル自体を直接実行するのではなく、呼び出し側の実行ファイルを
ビルドして動作を確認します。

実行ファイルは `build/bin/` に生成されます。

## functional_test に実行用プログラムを追加する

実際に起動するプログラムは `functional_test/` のサブフォルダに追加します。
テストごとに `CMakeLists.txt` と実行用ソースファイルを作成し、
`functional_test/CMakeLists.txt` に `add_subdirectory()` を追加します。

```text
functional_test/hello/
├── CMakeLists.txt
└── hello_test.cpp
```

`functional_test/CMakeLists.txt`:

```cmake
add_subdirectory(hello)
```

`functional_test/hello/CMakeLists.txt`:

```cmake
add_default_build(hello_test)
```

`hello_test.cpp` の例:

```cpp
#include "hello.h"

#include <iostream>
#include <string>

int main()
{
    const std::string result = hello::hello();
    std::cout << result << '\\n';

    return 0;
}
```

実行ファイルは `build/bin/hello_test` に生成されます。
変更後は、セットアップのビルド手順を実行し、最後に
`ctest --test-dir build --output-on-failure` でテストを実行します。

## GoogleTest の単体テストを追加する

単体テストは `test/` に置きます。GoogleTest は
`external/googletest/` の Git サブモジュールとして管理します。
初回取得時は次のコマンドを実行してください。

```bash
git submodule update --init --recursive
```

テストのソースファイルと同名のターゲットを `test/CMakeLists.txt` に追加します。

```text
test/
├── CMakeLists.txt
└── hello_UnitTest.cpp
```

`test/CMakeLists.txt`:

```cmake
include(${CMAKE_SOURCE_DIR}/cmake/add_gtest_executable.cmake)
add_gtest_executable(hello_UnitTest)
```

テストは次のコマンドでビルド・実行できます。

```bash
cmake --build build -j
ctest --test-dir build --output-on-failure
```

## たまごっちパラダイスの入力を PC で受け取る (tama_hid)

端末側プログラム (`firmware/tama_hid.c`) をたまごっちの RAM に読み込み、ボタンとホイールを UART で PC に送ります。
PC 側の `tama_hid` がそれを uinput の仮想キーボードに変換します。
通信の方式は [Paramix Studio](https://github.com/mameise/Paramix-Studio) (mameise, GPL-3.0-or-later) を元にしています。

```bash
cmake -S . -B build
cmake --build build --target tama_hid tama_hid_firmware
# たまごっちをダウンロード画面 (Planet, A, Connect, Download, Download) にしてから
build/bin/tama_hid --load build/firmware/tama_hid.bin
```

- 読み込んだ後はゲームは動きません。実機のCボタンを1秒間長押しすると元の画面に戻ります (フラッシュには書き込みません)。
- 読み込み済みなら `--load` なしで `build/bin/tama_hid` だけで入力を受け取れます。`--dry-run` で仮想キーボードを作らずにイベントを表示します。
- キー割り当ては `config/tama_hid.conf` (`--config` で変更) に `A = KEY_LEFT` の形式で書きます。A、B、WHEEL_PRESS、WHEEL_UP、WHEEL_DOWNを割り当てられます。Cは実機を元の画面に戻すためのボタンとして予約されています。
- 権限: `/dev/ttyUSB0` には `dialout` グループ、`/dev/uinput` には書き込み権限 (`sudo modprobe uinput` と udev ルールなど) が必要です。
- 端末側プログラムの実機での動作は未確認です。
