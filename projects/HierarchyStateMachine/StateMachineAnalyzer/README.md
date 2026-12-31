# StateMachineAnalyzer

`SimpleStateMachine` と `HierarchyStateMachineCore` の状態マシン定義から、
Markdown 形式の状態遷移表と Mermaid 形式の図を出力する C++20 ヘッダーオンリーライブラリです。
Boost などの外部ライブラリには依存しません。

## 設計

- `SimpleStateMachine` 本体とは別の子プロジェクトです。
- 実際のマシンオブジェクトから型を推論し、その型の初期状態・全状態・
  遷移を読み取ります。マシンの所有、変更、ガードの実行はしません。
- 遷移表の定義順と同一イベントに対する複数の遷移をそのまま出力します。
- ラベルを省略すると、コンパイラ固有の機能で状態・イベント・ガードの型名を
  取得します。利用者が指定したラベルは自動取得名より優先されます。

## ビルドとテスト

ワークスペースのルートから、親プロジェクトをビルドせずに実行できます。

```sh
cmake -S StateMachineAnalyzer -B StateMachineAnalyzer/build/debug -G Ninja \
  -DCMAKE_BUILD_TYPE=Debug
cmake --build StateMachineAnalyzer/build/debug
ctest --test-dir StateMachineAnalyzer/build/debug --output-on-failure
```

独立ビルドには隣接する `SimpleStateMachine/` と `HierarchyStateMachineCore/` が必要です。親プロジェクトから
利用する場合は、既存の `SimpleStateMachine` ターゲットを共有します。
CMake では `StateMachineAnalyzer::StateMachineAnalyzer` にリンクしてください。

構成後、`cmake --install StateMachineAnalyzer/build/debug --prefix <prefix>` で
アナライザと依存する２つの状態マシンをインストールできます。利用側の
`CMAKE_PREFIX_PATH` に `<prefix>` を指定し、次のように使用します。

```cmake
find_package(StateMachineAnalyzer 0.1 CONFIG REQUIRED)
target_link_libraries(your_target PRIVATE StateMachineAnalyzer::StateMachineAnalyzer)
# 階層型アナライザの場合は StateMachineAnalyzer::Hierarchy
```

## 使い方

状態マシン `machine` を作成し、アナライザに渡します。ラベルを省略すると
型名が使われます。

```cpp
#include <StateMachineAnalyzer/StateMachineAnalyzer.hpp>
#include <iostream>

namespace sma = StateMachineAnalyzer;

// machine は SimpleStateMachine::StateMachine のオブジェクト。
sma::StateMachineAnalyzer analyzer(machine);

analyzer.write_transition_table(std::cout);
analyzer.write_mermaid(std::cout);
```

個別にラベルを指定することもできます。配列は状態タプルと遷移タプルの
**宣言順**です。空文字は自動取得を意味します。

```cpp
const decltype(analyzer)::Labels labels{
    {"", "点灯"},                          // Off は自動、On は「点灯」
    {{{"", "CanTurnOn"}, {"", ""}}}        // イベント名は両方とも自動
};
analyzer.write_transition_table(std::cout, labels);
analyzer.write_mermaid(std::cout, labels);
```

配列の要素数は状態数・遷移数とコンパイル時に一致します。
指定したラベルの内容は利用者が管理してください。

完全な動作例は [`examples/main.cpp`](examples/main.cpp) にあります。
表と Mermaid ソースを別々に保存する例：

```sh
StateMachineAnalyzer/build/debug/examples/StateMachineAnalyzerExample --table > transitions.md
StateMachineAnalyzer/build/debug/examples/StateMachineAnalyzerExample --mermaid > states.mmd
```

Mermaid ソースの例：

```mermaid
stateDiagram-v2
    state "Off" as S0
    state "On" as S1
    [*] --> S0
    S0 --> S1 : TurnOn [TransitionGuardBase]
    S1 --> S0 : TurnOff
```

Mermaid 対応の表示環境で図として描画できます。

## 階層型マシンの出力

階層型マシンには追加ヘッダーを使用し、CMake では
`StateMachineAnalyzer::Hierarchy` にリンクします。

```cpp
#include <StateMachineAnalyzer/HierarchyStateMachineAnalyzer.hpp>

// machine は HierarchyStateMachine::StateMachine のオブジェクト。
StateMachineAnalyzer::StateMachineAnalyzer analyzer(machine);
analyzer.write_hierarchy(std::cout); // 親子関係、各図、全遷移表を Markdown 出力
analyzer.write_transition_table(std::cout); // 全遷移表のみ
analyzer.write_mermaid(std::cout);          // 最上位の図のみ
analyzer.write_mermaid_for<Child>(std::cout); // Child の直接の子の図
analyzer.write_region_mermaid<Parent, RegionTag>(std::cout); // リージョンの図
```

[`examples/hierarchy_main.cpp`](examples/hierarchy_main.cpp) は直交リージョン、
内部遷移、履歴を含む完全な例です。

```sh
StateMachineAnalyzer/build/debug/examples/StateMachineAnalyzerHierarchyExample > hierarchy.md
```

レポートは最上位、各親の直接の子、および各リージョンを別々の Mermaid 状態図
として出力します。同じ図に属する通常遷移だけを矢印で表示します。
**階層・リージョンをまたぐ遷移、内部遷移、履歴遷移は図には描かず、全遷移表に
種類・ガード・Action とともに記載します。** 親子・リージョン・初期子の関係も
別の表に出力します。ラベルを省略すると状態・イベント・ガード・内部 Action・
リージョンの型名を使用でき、個別の明示指定が優先されます。

## 制約とエラー

- 現在のアクティブ状態や実行時のガード判定結果ではなく、静的な定義を出力します。
  `execute_action()` の Action は遷移表に登録されないため出力されません。
  内部遷移に登録された Action は出力されます。
- 型名の取得は GCC・Clang の `__PRETTY_FUNCTION__` または MSVC の
  `__FUNCSIG__` に依存します。GCC・Clang・MSVC で動作を確認しています。
  対応していないコンパイラや、名前を取得できない型では明示的なラベルが必要です。
- 自動取得名は名前空間とテンプレート引数を除いた型名です。例えば
  `TransitionGuardBase<Off, TurnOn, On>` は `TransitionGuardBase` と表示されます。
  関数オブジェクト型のガードはその型名を表示します。型エイリアスの別名や
  通常の関数名は取得しません。
- ガード名は説明用ラベルです。`TransitionGuardBase` にバインドされた派生型や
  条件式を自動取得・検証するものではありません。ガードなしの遷移にガード名を
  明示するとエラーになります。
- 状態名は重複不可、イベント名とガード名は重複可能です。同じ親に属する
  リージョンの名前は重複できません。名前には英数字、
  半角スペース、`_`、`-`、`.` と日本語などの非 ASCII 文字を使えます。
  UTF-8 などの文字コードの妥当性は検査しません。改行や `|`、引用符など、
  出力形式を壊し得る文字は使用できません。名前空間やテンプレート引数だけが
  異なる状態型などで自動取得名が重複する場合や、名前に使えない文字がある場合は、
  明示的なラベルを指定してください。
- MSVC で UTF-8 のソースコードに日本語ラベルを記述する場合は、利用側の
  ターゲットにも `/utf-8` を指定してください。
- `Labels` の文字列は `std::string_view` です。参照先は出力が終わるまで
  有効にしてください。アナライザはマシンとラベルを保持しません。
- 自動取得できない名前、無効または重複した状態名は出力前に
  `std::invalid_argument`、ストリームの書き込み失敗は
  `std::ios_base::failure` で通知します。ストリーム側ですでに出力済みの
  内容を取り消すことはできません。
