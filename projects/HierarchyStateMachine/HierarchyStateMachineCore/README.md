# HierarchyStateMachineCore

`SimpleStateMachine` の状態・イベント・遷移・コンテキストなどを利用する、
C++20 のヘッダーオンリー階層型状態マシンです。Boost などの外部ライブラリには
依存しません。

親・子・孫以降の深さにライブラリ固有の固定上限はありません。階層はコンパイル時に
定義するため、実際に扱える深さはコンパイラやメモリなどの資源に制約されます。
通常は最上位から葉までの１本の状態経路がアクティブです。直交リージョンを
定義すると、各リージョンで１本ずつ同時にアクティブになります。

既存のフラットな `SimpleStateMachine::StateMachine` を階層ごとに配置するのではなく、
既存の基底型と遷移型を再利用し、階層の処理は専用のマシンが担当します。
このサブプロジェクトを分けたのは、親プロジェクトの実行ファイルに設定されている
SSH・SCP 処理を動かさずに、ライブラリを単独でビルド・テストするためです。

## ビルドとテスト

ワークスペースのルートから：

```sh
cmake -S HierarchyStateMachineCore -B HierarchyStateMachineCore/build/debug -G Ninja \
  -DCMAKE_BUILD_TYPE=Debug
cmake --build HierarchyStateMachineCore/build/debug
ctest --test-dir HierarchyStateMachineCore/build/debug --output-on-failure
HierarchyStateMachineCore/build/debug/examples/HierarchyStateMachineExample
```

隣接する `SimpleStateMachine/` が必要です。CMake では
`HierarchyStateMachineCore::HierarchyStateMachineCore` にリンクすると、ヘッダーと
依存先の設定が伝播します。

構成後、`cmake --install HierarchyStateMachineCore/build/debug --prefix <prefix>`
で `SimpleStateMachine` を含むヘッダーと CMake パッケージをインストールできます。
利用側は `CMAKE_PREFIX_PATH` に `<prefix>` を指定し、次のように利用します。

```cmake
find_package(HierarchyStateMachineCore 0.1 CONFIG REQUIRED)
target_link_libraries(your_target PRIVATE HierarchyStateMachineCore::HierarchyStateMachineCore)
```

## 階層の定義

```cpp
#include <HierarchyStateMachine/HierarchyStateMachine.hpp>
#include <tuple>

namespace hsm = HierarchyStateMachine;
namespace ssm = SimpleStateMachine;

struct Parent : hsm::HierarchicalStateBase {};
struct Child : hsm::HierarchicalStateBase {};
struct Grandchild : hsm::HierarchicalStateBase {};
struct Stopped : hsm::HierarchicalStateBase {};
struct Stop : ssm::EventBase {};

// StateNode<状態, 直接の親, 初期子状態>
using Nodes = std::tuple<
    hsm::StateNode<Parent, void, Child>,
    hsm::StateNode<Child, Parent, Grandchild>,
    hsm::StateNode<Grandchild, Child>,
    hsm::StateNode<Stopped>>;

using Machine = hsm::StateMachine<
    Parent, Nodes,
    std::tuple<ssm::Transition<Parent, Stop, Stopped>>>;

Machine machine;
machine.start(); // Parent -> Child -> Grandchild の順に入る
bool child_active = machine.is_active<Child>();
auto levels = machine.depth();             // 3
const auto& root = machine.state_at(0);    // StateBase の const 参照
const auto& child = machine.active_state<Child>(); // 具体型の const 参照
machine.execute_action<Child>();            // アクティブな Child の Act()
machine.process_event(Stop{});
machine.stop();                            // アクティブ状態を退出
machine.start();                           // 初期階層から再開
```

`StateNode` の親に `void` を指定すると最上位状態を表します。初期子に `void` を
指定すると葉状態、または後述の直交リージョンを持つ状態を表します。通常の子を持つ
状態には、必ず直接の子の１つを初期子として指定してください。親子の循環、
存在しない状態、重複した状態型などはコンパイル時エラーです。

`stop()` はアクティブな全状態を内側から外側へ退出し、同じ深さでは状態宣言順の
逆順に退出します。直交リージョンもすべて退出し、Exit のトレースが通知されます。
停止時の履歴は記録・保持されます。再開時の `start()` 自体は初期階層に入り、
保持した履歴は後の履歴遷移で利用できます。状態オブジェクトとそのデータは保持されます。
開始前・停止済みの `stop()` は `std::logic_error`、Exit 例外は伝播してマシンを
故障状態にします。デストラクターは Exit を実行しません。

## イベントと遷移

- イベントは各リージョンへ届け、最も深いアクティブ状態から親へ順に探索します。
- 同じ状態・イベントの候補は遷移表の定義順にガードを評価し、最初に成立した
  遷移を選択します。子で成立する遷移がなければ親を探索します。別リージョンの
  競合しない遷移は１回のイベントで複数実行します。
- 競合する場合は深い状態を優先し、同じ深さでは `StateNode` の宣言順を優先します。
  選択された遷移のガードはすべて、遷移前のアクティブ状態に対して評価します。
  ガードが成立した最初の候補が別リージョンの優先遷移と競合した場合は、その候補を
  見送り、同じ状態の後続候補には切り替えません。
- 外部遷移では、退出は内側から外側、進入は外側から内側です。兄弟間遷移では
  共通の親を維持します。親から子、子から親、自己への外部遷移では対象となる
  親または自己を退出して再進入します。同じ深さの退出は状態宣言順の逆、
  進入はリージョン宣言順です。
- 複合状態への通常の進入後は、その初期子をたどって葉まで進入します。

### 内部遷移

イベントに応じて Action を実行し、状態や子孫を維持します。Entry / Exit は
実行しません。外部の自己遷移とは異なります。

```cpp
struct Update : ssm::EventBase {};
struct UpdateAction {
    void operator()(Child& state, const Update&) const {
        state.Act();
    }
};

using T = hsm::InternalTransition<Child, Update, UpdateAction>;
// Guard を指定する場合: InternalTransition<Child, Update, UpdateAction, Guard>
```

Action は `State&` に加え、`const Event&` と `Context&` を必要に応じて受け取れます。
既存の明示的な `execute_action()` も引き続き利用できます。

### 浅い履歴と深い履歴

```cpp
struct Resume : ssm::EventBase {};
using ResumeDeep = hsm::HistoryTransition<
    Stopped, Resume, Parent, hsm::HistoryMode::deep>;
// 直接の子だけ復元する場合は HistoryMode::shallow。
```

履歴は複合状態の退出時に記録されます。浅い履歴は直接の子を復元し、その子の
初期子に進みます。深い履歴は孫以降も復元します。直交リージョンでは各リージョンを
復元します。履歴がまだない場合は初期子を使用します。ガードは通常の遷移と同様に
指定でき、ターゲット型は `Parent` です。

### 直交リージョン

```cpp
struct Active : hsm::HierarchicalStateBase {};
struct Manual : hsm::HierarchicalStateBase {};
struct Auto : hsm::HierarchicalStateBase {};
struct FanOff : hsm::HierarchicalStateBase {};
struct FanOn : hsm::HierarchicalStateBase {};
struct ModeRegion {};
struct FanRegion {};

using ParallelNodes = std::tuple<
    hsm::StateNode<Active>,
    hsm::StateNode<Manual, Active, void, ModeRegion>,
    hsm::StateNode<Auto, Active, void, ModeRegion>,
    hsm::StateNode<FanOff, Active, void, FanRegion>,
    hsm::StateNode<FanOn, Active, void, FanRegion>>;
using Regions = std::tuple<
    hsm::Region<Active, ModeRegion, Manual>,
    hsm::Region<Active, FanRegion, FanOff>>;
using ParallelMachine = hsm::StateMachine<
    Active, ParallelNodes, std::tuple<>, void, Regions>;
```

並行する複合状態では `StateNode` の初期子を `void` とし、各 `Region` で初期子を
指定します。リージョンをまたぐ遷移では、共通の並行状態を維持しつつ、その直下の
すべてのリージョンを退出し、遷移先と他リージョンの初期状態に進入します。

`is_active<State>()` と `active_state<State>()` はリージョンを問わず利用できます。
`active_count()` と `active_state_at(index)` で全アクティブ状態を状態宣言順に
取得できます。`depth()` は最大階層数を返します。`state_at(level)` は同じ階層に
複数のアクティブ状態があると `std::logic_error` を送出するため、
並行時は型またはアクティブ状態のインデックスで取得してください。
参照を返す API は戻った後のアクセスを保護しないため、並行更新中に状態データを
読み取るときは、次の `with_active_state<State>()` を使います。

```cpp
machine.with_active_state<Manual>([](const Manual& state) {
    // 必要な値をこの中でコピーする。state の参照は保存しない。
    (void)state;
});
```

このコールバックと各マシン操作は内部ロックで直列化されます。
外部 Context の同期、参照の寿命、コールバック中のデッドロックなどの注意点は
[スレッド間の同期](../SimpleStateMachine/README.md#スレッド間の同期と状態の読み取り)を参照してください。

## ガードと Action

従来の `TransitionGuardBase`、`ActionGuardBase`、関数オブジェクト型のガードを
利用できます。親のガードで子孫の状態を調べる場合は、
`HierarchicalTransitionGuardBase` の `ActiveStatesView` を使用します。

```cpp
using View = hsm::ActiveStatesView<Nodes>;
using GuardBase = hsm::HierarchicalTransitionGuardBase<
    Parent, Stop, Stopped, void, View>;

struct CanStop : GuardBase {
    bool CanTrans(const Parent&, const Stop&, const Stopped&,
                  const View& active) const override
    {
        return active.is_active<Grandchild>();
    }
};
```

遷移に `GuardBase` を指定し、既存の `ssm::bind_transition_guard<index>(guard)` で
ガードをバインドします。コンテキストがある場合は `void` の代わりにその型を指定し、
`CanTrans` の `active` の直前で `const Context&` を受け取ります。
ビューはガード呼び出し中のみ使用してください。ガード用の関数オブジェクトにも
ビューを渡せます。完全な例は [`examples/main.cpp`](examples/main.cpp) にあります。

`HierarchicalStateBase` は既存の `StateBase` を継承し、明示実行する `Act()` を
追加します。既存の `StateBase` 派生型も状態として使用でき、従来どおり
`execute_action<State, Action>()` で callable を実行できます。
Action はアクティブな親・子・孫のどの状態にも個別に実行できます。
既存の `SMContextBase` に `SMStrategyBase<State, Context>` の参照を登録すれば、
各状態の Entry / Exit / Act を Strategy に委譲できます。

## トレース

`SimpleStateMachine::TraceSink` を `machine.set_trace_sink(&sink)` で登録すると、
フラット型と同じレコードを受け取れます。`nullptr` で解除でき、初期状態では無効です。
使用例、型名、所有権、例外と再入の制約は
[フラット型 README のトレース](../SimpleStateMachine/README.md#トレース)を参照してください。

直交リージョンでは、各候補のガード結果と選択・競合を選択順に通知し、その後
実際の Exit、内部 Action、Entry を実行順に通知します。履歴復元でも実際の各 Entry を
通知します。選択は実行完了を意味せず、後続のガードが例外を送出した場合、
選択済みの遷移も実行されません。イベント終了通知は正常に処理が完了した場合のみ出ます。

## 設計と制約

- 状態ごとの動作を切り替える **State パターン**と、処理を差し替える
  **Strategy パターン**を利用できます。親子構造は Composite の考え方に近いものの、
  GoF の Composite をそのまま実装したものではありません。
- 終了状態、Deferred Event、イベントキューは未実装です。
- 階層の表・図の出力については、
  [`StateMachineAnalyzer`](../StateMachineAnalyzer/README.md) を参照してください。
- マシン・コンテキスト・Strategy・バインドされたガードの所有権は明確に分離され、
  参照先はマシンより長生きする必要があります。状態の実体はマシンが保持します。
- ガード例外は伝播しますが状態は変更されません。Entry / Exit / Action で例外が
  発生すると例外を伝播し、マシンは故障状態になります。同一マシンへのコールバック中の
  再入は禁止です。外部で共有するオブジェクトは別途同期してください。
