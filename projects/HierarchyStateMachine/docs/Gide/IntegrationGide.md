# 状態マシンライブラリ導入ガイド

## 1. 目的と構成

このプロジェクトでは、装置やアプリケーションの状態とイベントに応じた動作を、
C++ の型と遷移定義で表現します。すべて C++20 のヘッダーオンリーライブラリで、
Boost などの外部ライブラリには依存しません。

| プロジェクト | 役割 |
|---|---|
| [SimpleStateMachine](../../SimpleStateMachine/README.md) | 単一の状態を持つフラットな状態マシン |
| [HierarchyStateMachineCore](../../HierarchyStateMachineCore/README.md) | 親・子・孫などを持つ階層型状態マシン |
| [StateMachineAnalyzer](../../StateMachineAnalyzer/README.md) | 状態マシンの定義から遷移表や Mermaid 図を出力 |

階層型は、フラットなマシンを階層ごとに入れ子にするのではなく、
`SimpleStateMachine` の状態・イベント・遷移などの型を再利用し、
専用の階層型マシンが親子関係と遷移を管理します。
アナライザはマシンを変更せず、遷移の**静的な定義**を出力します。

## 2. 必要な環境

- C++20 対応コンパイラ。GCC、Clang、MSVC で動作確認しています。
- CMake でビルドする場合は CMake 3.25 以上。下記の `-G Ninja` を使う場合は Ninja。
- Mermaid 図の表示には Mermaid 対応の Markdown 表示環境。
  図のソースや表を出力するだけなら不要です。

ライブラリのビルド・利用に Python や Node.js は必要ありません。
ソースとして配置する場合は、利用する各プロジェクトのディレクトリを保ってください。
現在の `StateMachineAnalyzer` の CMake 構成には、フラット型のみの用途でも
隣接する `SimpleStateMachine` と `HierarchyStateMachineCore` の両方が必要です。

## 3. 基本用語と共通の型

| 用語 | 意味 |
|---|---|
| State | 動作のモード。`StateBase` または `HierarchicalStateBase` の派生型として定義 |
| Event | 遷移を要求する出来事。通常は `EventBase` の派生型として定義 |
| Transition | 遷移元・イベント・遷移先と、必要に応じてガードを指定する型 |
| Entry / Exit | 状態へ入るときの `on_entry()` / 状態から出るときの `on_exit()` |
| Guard | 遷移や明示的 Action を許可するか判定する条件 |
| Action / Act | 状態に対して実行する処理。通常の外部遷移では自動実行されない |
| Context / Strategy | 共有オブジェクトへの参照をまとめる仕組み / 状態の処理を差し替える仕組み |

主な基底型は `SimpleStateMachine` 名前空間にあります。
`SMContextBase<T...>` は登録されたオブジェクトを**所有せず参照**します。
`SMStrategyBase<State, Context>` は Entry・Exit・Action の委譲先となる
インターフェースです。綴りは現行 API の `SMStrategyBase` を使用します。
Strategy は自動実行されず、状態や Action から明示的に呼び出します。
利用例は[階層型サンプル](../../HierarchyStateMachineCore/examples/main.cpp)を参照してください。

## 4. フラットな状態マシン

次は単独でコンパイルできる例です。初期状態を `Off` とし、
`SwitchOn` / `SwitchOff` イベントで状態を切り替えます。

```cpp
#include <SimpleStateMachine/StateMachine.hpp>

#include <cassert>
#include <tuple>

namespace ssm = SimpleStateMachine;

struct SwitchOn : ssm::EventBase {};
struct SwitchOff : ssm::EventBase {};
struct Off : ssm::StateBase {};
struct On : ssm::StateBase {};

using Machine = ssm::StateMachine<
    Off,
    std::tuple<Off, On>,
    std::tuple<ssm::Transition<Off, SwitchOn, On>,
               ssm::Transition<On, SwitchOff, Off>>>;

int main()
{
    Machine machine;
    machine.start();                         // Off に進入
    const bool handled = machine.process_event(SwitchOn{});
    assert(handled && machine.is_active<On>());
    (void)handled;
}
```

`start()` は初期状態の Entry を呼びます。`process_event()` は一致する遷移の
ガードを評価し、成立した最初の遷移について Exit、Entry の順に実行します。
処理できれば `true`、一致する遷移がないかガードがすべて不成立なら `false` です。
通常の自己遷移でも Exit と Entry を実行します。
イベントは `process_event()` に渡された静的な型で照合されます。

Action は `execute_action<State, Action>()` で明示的に実行します。
遷移ガードや Action ガード、共有コンテキストを使う例と所有権の詳細は
[フラット型 README](../../SimpleStateMachine/README.md) にあります。

## 5. 階層型状態マシン

階層は `StateNode<状態, 直接の親, 初期子>` の集合として定義します。
最上位の親には `void` を指定し、通常の複合状態には直接の初期子を指定します。
以下では `Online` → `Operating` → `Working` の３階層を作ります。

```cpp
#include <HierarchyStateMachine/HierarchyStateMachine.hpp>
#include <StateMachineAnalyzer/HierarchyStateMachineAnalyzer.hpp>

#include <cassert>
#include <iostream>
#include <tuple>

namespace hsm = HierarchyStateMachine;
namespace ssm = SimpleStateMachine;
namespace sma = StateMachineAnalyzer;

struct Online : hsm::HierarchicalStateBase {};
struct Operating : hsm::HierarchicalStateBase {};
struct Working : hsm::HierarchicalStateBase {};
struct Offline : hsm::HierarchicalStateBase {};
struct Stop : ssm::EventBase {};
struct Start : ssm::EventBase {};

using Nodes = std::tuple<
    hsm::StateNode<Online, void, Operating>,
    hsm::StateNode<Operating, Online, Working>,
    hsm::StateNode<Working, Operating>,
    hsm::StateNode<Offline>>;

using Machine = hsm::StateMachine<
    Online, Nodes,
    std::tuple<ssm::Transition<Online, Stop, Offline>,
               ssm::Transition<Offline, Start, Online>>>;

int main()
{
    Machine machine;
    machine.start();                         // Online -> Operating -> Working
    assert(machine.is_active<Working>());
    assert(machine.is_active<Online>());
    assert(machine.depth() == 3);

    const bool handled = machine.process_event(Stop{});
    assert(handled && machine.is_active<Offline>());
    (void)handled;

    sma::StateMachineAnalyzer analyzer(machine);
    analyzer.write_hierarchy(std::cout);     // Markdown レポート
}
```

イベントは最も深いアクティブ状態から親へ探索します。上記の `Stop` は
`Working`、`Operating` に該当する遷移がないため、`Online` の遷移で処理されます。
その際の退出順は `Working` → `Operating` → `Online`、その後 `Offline` に進入します。
兄弟間の外部遷移では共通の親を維持します。

`is_active<State>()` で親・子を型指定して確認し、`active_state<State>()` で
アクティブな状態の読み取り専用参照を取得できます。`HierarchicalStateBase` の
`Act()` は `execute_action<State>()` で明示的に呼びます。
親の遷移ガードで子孫の状態を参照する場合は `ActiveStatesView` を使用します。
ガードや Context を含む完全な例は
[階層型サンプル](../../HierarchyStateMachineCore/examples/main.cpp)にあります。

### 内部遷移・履歴・直交リージョン

- **内部遷移**：`InternalTransition<State, Event, Action>`。
  状態や子孫を維持して Action を実行し、Entry / Exit は実行しません。
- **履歴遷移**：`HistoryTransition<Source, Event, Target, HistoryMode::shallow>`
  または `HistoryMode::deep`。浅い履歴は直接の子を復元し、その子の初期状態へ進みます。
  深い履歴は孫以降も復元します。履歴がなければ初期状態に入ります。
- **直交リージョン**：`Region<Parent, Tag, Initial>` で複合状態内に複数の
  同時アクティブな状態経路を定義します。イベントは各リージョンに届け、
  競合しない遷移は１回のイベントで複数実行します。

競合時は深い状態を優先し、同じ深さでは `StateNode` の宣言順を優先します。
ガードは遷移前のアクティブ状態を参照します。直交状態では `depth()` は最大階層数、
`active_count()` / `active_state_at(index)` は全アクティブ状態を扱います。
`state_at(level)` は同じ階層に複数のアクティブ状態があると例外になります。
詳細と定義例は[階層型 README](../../HierarchyStateMachineCore/README.md)、
すべてを組み合わせた例は[アナライザの階層型サンプル](../../StateMachineAnalyzer/examples/hierarchy_main.cpp)を参照してください。

## 6. 遷移表と図の出力

フラット型には `<StateMachineAnalyzer/StateMachineAnalyzer.hpp>` を、
階層型には上記の追加ヘッダーを使用します。

| 主な関数 | 出力内容 |
|---|---|
| `write_transition_table(stream)` | Markdown 遷移表 |
| `write_mermaid(stream)` | フラット型の図、または階層型の最上位の図 |
| `write_hierarchy(stream)` | 階層型の親子関係、分割図、全遷移表 |
| `write_mermaid_for<Parent>(stream)` | 親の直接の子の図 |
| `write_region_mermaid<Parent, Tag>(stream)` | 指定リージョンの図 |

階層型の図は親やリージョンごとに分割します。階層・リージョンをまたぐ遷移、
内部遷移、履歴遷移は図に描かず、全遷移表に記載します。
ラベル未指定時は型名を自動取得できますが、コンパイラ固有機能を使います。
エイリアス名や、基底型を通してバインドした派生ガードの実際の型名は自動取得しません。
型名が重複する場合などは明示ラベルを指定してください。
詳しくは[アナライザ README](../../StateMachineAnalyzer/README.md)を参照してください。

## 7. プロジェクトへの組み込み

例えば、このリポジトリ直下の `consumer/` に利用側の `CMakeLists.txt` と
上記の階層型サンプルを `main.cpp` として置く場合：

```cmake
cmake_minimum_required(VERSION 3.25)
project(Consumer LANGUAGES CXX)

add_subdirectory("../StateMachineAnalyzer"
                 "${CMAKE_CURRENT_BINARY_DIR}/StateMachineAnalyzer")

add_executable(consumer main.cpp)
target_link_libraries(consumer PRIVATE StateMachineAnalyzer::Hierarchy)
```

```sh
cmake -S consumer -B consumer/build -G Ninja
cmake --build consumer/build --target consumer
./consumer/build/consumer > hierarchy.md
```

`StateMachineAnalyzer::Hierarchy` は階層型とフラット型の依存設定を伝播します。
アナライザを使用しない場合は `HierarchyStateMachineCore` または
`SimpleStateMachine` を `add_subdirectory()` で追加し、それぞれ
`HierarchyStateMachineCore::HierarchyStateMachineCore` または
`SimpleStateMachine::SimpleStateMachine` をリンクします。
フラット型アナライザのみなら `StateMachineAnalyzer::StateMachineAnalyzer` を使用します。

インストールして利用する場合は、子プロジェクトのビルドディレクトリに対して
`cmake --install <build-dir> --prefix <prefix>` を実行します。アナライザの単独ビルドを
インストールすると、依存する状態マシンもインストールされます。利用側では
`CMAKE_PREFIX_PATH` に `<prefix>` を指定し、次のように読み込みます。

```cmake
find_package(StateMachineAnalyzer 0.1 CONFIG REQUIRED)
target_link_libraries(consumer PRIVATE StateMachineAnalyzer::Hierarchy)
```

既存の親プロジェクトには SSH / SCP を使うビルド処理があります。
ライブラリだけを検証する場合は各子プロジェクトの README にある単独ビルドか、
上記のように対象ターゲットを明示する方法を使用してください。

## 8. 運用上の注意

- `stop()` はアクティブ状態の Exit を実行します。階層型では内側から外側へ退出し、
  履歴を保持します。再度の `start()` は初期状態から再開します。停止前後の操作や
  例外時の詳細は各状態マシンの README を参照してください。
- 両マシンに `SimpleStateMachine::TraceSink` を登録すると、イベント・ガード・
  遷移選択・Entry / Exit・Action を同期コールバックで観測できます。初期状態では無効です。
  詳細と使用例は[トレースの説明](../../SimpleStateMachine/README.md#トレース)を参照してください。
- 状態オブジェクトはマシンが保持します。一方、Context が参照するオブジェクト、
  Strategy、マシンにバインドしたガードなどは呼び出し側が所有し、
  参照先がマシンより長く生存するようにします。
- ガード中の例外は伝播しますが、遷移は実行されません。Entry / Exit / Action 中の
  例外は伝播し、マシンは故障状態になります。外部への副作用は巻き戻りません。
- 同一マシンの公開操作は内部で直列化されます。状態データの並行読み取りには
  `with_active_state<State>()` を使用してください。既存の参照返却 API の利用時や、
  外部 Context などの共有データには別途同期が必要です。コールバック中の同一マシンへの
  再入は禁止です。詳細は[スレッド間の同期](../../SimpleStateMachine/README.md#スレッド間の同期と状態の読み取り)を参照してください。
- 終了状態、Deferred Event、イベントキューは未実装です。
- `EventBase` と `SMContextBase` は非仮想デストラクターを持ちます。
  これらの基底ポインターを介して派生オブジェクトを削除しないでください。
