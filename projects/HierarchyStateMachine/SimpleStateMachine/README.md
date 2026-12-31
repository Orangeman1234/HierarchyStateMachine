# SimpleStateMachine

C++20 標準ライブラリのみを使用する、フラットな状態マシンライブラリです。
状態とイベントを別の型として定義し、コンパイル時の遷移表により、
イベントに応じた Entry・Exit と、明示的に呼び出す Action を同期的に実行します。
Phase 1 の基本機能に加えて、遷移と Action のガード条件を実装しています。

遷移表と Mermaid 状態遷移図の出力については、別プロジェクトの
[`StateMachineAnalyzer`](../StateMachineAnalyzer/README.md) を参照してください。
階層型状態マシンについては、
[`HierarchyStateMachineCore`](../HierarchyStateMachineCore/README.md) を参照してください。

## 構成と設計

- `StateBase`：Entry / Exit をオーバーライドできる状態の基底クラス。
- `EventBase`：利用者が定義するイベントの基底クラス。デストラクターは非仮想のため、
  基底型のポインターを介して削除しないでください。
- `TransitionGuardBase` / `ActionGuardBase`：派生ガードを基底クラス参照で扱うための
  型付きインターフェース。
- `SMContextBase<T...>`：共有オブジェクトへの参照を複数保持できる基底クラス。
- `SMStrategyBase<State, Context>`：Entry・Exit・Action の処理を状態ごとに
  差し替えるための型付き Strategy インターフェース。
- `Transition<Source, Event, Target, Guard>`：型による遷移定義。
- `StateMachine<Initial, States, Transitions>`：状態の所有、初期化、
  イベント処理および現在状態の管理。

以前の `State`、`Event`、`TransitionGuard`、`ActionGuard` は互換別名として残しています。
`SMContext<T...>` は `SMContextBase<T...>` の別名です。

## 公開ヘッダー

| 主な型 | ヘッダー |
|---|---|
| `StateBase` | `SimpleStateMachine/StateBase.hpp` |
| `EventBase` | `SimpleStateMachine/EventBase.hpp` |
| `SMContextBase` | `SimpleStateMachine/SMContextBase.hpp` |
| `SMStrategyBase` | `SimpleStateMachine/SMStrategyBase.hpp` |
| `TransitionGuardBase` | `SimpleStateMachine/TransitionGuardBase.hpp` |
| `ActionGuardBase` | `SimpleStateMachine/ActionGuardBase.hpp` |
| `Transition` | `SimpleStateMachine/Transition.hpp` |
| `TransitionGuardBinding` | `SimpleStateMachine/TransitionGuardBinding.hpp` |
| `TraceSink` / `TraceRecord` / `TraceKind` | `SimpleStateMachine/Trace.hpp` |
| `StateMachine` | `SimpleStateMachine/StateMachine.hpp` |

`StateMachine.hpp` は上記の各型を引き続き含みます。従来の `State.hpp`、
`Event.hpp`、`SMContext.hpp`、`SMStrategy.hpp`、`Guard.hpp` も互換用の
転送ヘッダーとして残しているため、既存のインクルードは変更不要です。

すべての状態はマシン内に保持されます。状態は `StateBase` の公開派生型とし、
状態型は重複できません。共有オブジェクトを使わない場合、状態は既定構築可能で
ある必要があります。状態固有データは退出しても保持されます。
遷移の両端は状態一覧に含める必要があります。同じ遷移元とイベントに
複数の遷移を定義した場合は、定義順にガードを評価します。遷移時の状態生成や、ライブラリ自体による
動的確保・実行時型判定はありません。利用者の状態やコールバックは
独自に動的確保できます。

## ビルドとテスト

このディレクトリで実行します。CMake 3.25 以上、C++20 コンパイラ、
プリセットを使用する場合は Ninja が必要です。

```sh
cmake --preset developer
cmake --build --preset developer
ctest --preset developer
./build/debug/examples/SimpleStateMachineExample
```

このサブディレクトリは親プロジェクトからも `add_subdirectory` で読み込まれ、
`SimpleStateMachine::SimpleStateMachine` ターゲットを提供します。
親プロジェクトの既存実行ファイルには SSH / SCP を使うビルド処理があります。
ライブラリの検証時にそれらを実行したくない場合は、上記の単独ビルドを
使用してください。`BUILD_TESTING=OFF` でテストを無効にできます。

## インストールと利用

上記の単独ビルドを構成後、任意のプレフィックスへインストールできます。

```sh
cmake --install build/debug --prefix "$HOME/.local"
```

利用側の CMake では次を指定し、必要なら構成時に
`-DCMAKE_PREFIX_PATH="$HOME/.local"` を渡してください。

```cmake
find_package(SimpleStateMachine 0.1 CONFIG REQUIRED)
target_link_libraries(your_target PRIVATE SimpleStateMachine::SimpleStateMachine)
```

ヘッダー、CMake パッケージ、MIT ライセンスがインストールされます。
現在のパッケージバージョンは `0.1.0` です。

## API ドキュメントの生成

Doxygen をインストールし、このディレクトリで次を実行します。

```sh
doxygen Doxyfile
```

生成された `docs/html/index.html` をブラウザーで開いてください。
この Doxyfile の入力・出力パスは、コマンドを実行するディレクトリを基準とします。

## 使用方法

```cpp
#include <SimpleStateMachine/StateMachine.hpp>
#include <tuple>

namespace ssm = SimpleStateMachine;

struct SwitchOn : ssm::EventBase {};
struct SwitchOff : ssm::EventBase {};
struct Off : ssm::StateBase {};
struct On : ssm::StateBase {};

using Machine = ssm::StateMachine<
    Off, std::tuple<Off, On>,
    std::tuple<ssm::Transition<Off, SwitchOn, On>,
               ssm::Transition<On, SwitchOff, Off>>>;

Machine machine;
machine.start();                  // Off に進入
bool handled = machine.process_event(SwitchOn{});
bool on = machine.is_active<On>();
const ssm::StateBase& current = machine.current_state();
```

`start()` は初期状態の `on_entry()` を実行します。一致する遷移があれば
`process_event()` は遷移ガードを評価し、成立した最初の遷移について
遷移元の `on_exit()`、遷移先の `on_entry()` の順に実行して `true` を返します。
一致する遷移がない場合や遷移ガードがすべて不成立の場合は、
Exit、Entry を実行せず `false` を返します。遷移時に Action は実行されません。
イベントは `process_event()` に渡された**静的な型**に完全一致するものだけが
対象です。自己遷移も Exit と Entry を実行します。

`stop()` はアクティブ状態の `on_exit()` を実行し、未開始状態に戻します。
再度 `start()` すると初期状態に入ります。状態オブジェクトとそのデータ、
コンテキスト、ガードのバインドは保持されます。開始前や停止済みの `stop()` は
`std::logic_error` です。退出処理が例外を送出した場合は例外を伝播し、
マシンは故障状態になります。トレースを有効にしている場合、停止時の Exit も通知します。

`current_state()` は読み取り専用参照を
返し、その参照はマシンより長く生存できません。現在の実装では、保持中に
別の状態へ遷移しても参照先オブジェクト自体は有効ですが、既に非アクティブに
なっている場合があります。参照を返した後はマシン内部のロックが解除されるため、
他スレッドが状態を変更し得る場合は、後述の `with_active_state()` を使用してください。

開始前のイベント処理・Action 実行・状態取得、二重開始、コールバック中の同一マシンへの
再入、および故障後の操作は `std::logic_error` となります。Entry、Exit、
Action の構築・実行が例外を送出した場合は例外を伝播し、マシンを故障状態に
します。外部への副作用は巻き戻さず、復旧には新しいマシンが必要です。
デストラクターは Exit を実行しません。

## 遷移ガードと Action ガード

遷移の第4引数に、遷移元・イベント・遷移先と共有オブジェクトに対応する
`TransitionGuardBase` の型を指定します。派生クラスで `CanTrans()` を実装し、
実際のガードをマシンのコンストラクターに渡します。

```cpp
using TurnOnGuard = ssm::TransitionGuardBase<Off, TurnOn, On, LampContext>;

struct CanTurnOn : TurnOnGuard {
    bool CanTrans(const Off&, const TurnOn&, const On&, const LampContext& context) const override {
        const auto& power = context.get<PowerSupply>();
        return power.is_power_available() && power.is_safety_switch_on();
    }
};

using TurnOnTransition = ssm::Transition<Off, TurnOn, On, TurnOnGuard>;

CanTurnOn guard;
const TurnOnGuard& guard_ref = guard;
Machine machine(context, ssm::bind_transition_guard<0>(guard_ref));
```

`<0>` は遷移表における **0 始まりのインデックス**です。複数の遷移ガードが
必要な場合、`bind_transition_guard<1>(another_guard)` のように追加します。
遷移表の順序を変えた場合はインデックスも合わせて変更してください。
必要なバインドが不足・重複した場合、コンストラクターは `std::invalid_argument` を
送出します。型の合わないバインドはコンパイルエラーです。

ガードは呼び出し側が所有し、**マシンが破棄されるまで生存**させてください。
`bind_transition_guard()` には一時オブジェクトを渡せません。マシンは基底型の参照を
保持して仮想関数を呼び出すため、ガードの状態変更も後の判定に反映されます。
共有オブジェクトを使用しない場合は `TransitionGuardBase<Off, TurnOn, On>` とし、
`CanTrans()` の最後の引数を省略します。

上記の `Off`、`On`、`LampContext`、`Machine` を含む完全な例は `tests/mytest_main.cpp` にあります。
`&&` は両方の条件が `true` のときだけ `true` になります。いずれかの条件で
成立させる場合は `||` を使用します。

従来の既定構築可能な関数オブジェクトによるガードも引き続き使用できます。
その場合は遷移の第4引数に関数オブジェクト型を直接指定し、コンストラクターへの
バインドは不要です。共有オブジェクトがない場合は `(const Source&, const Event&,
const Target&)`、ある場合は追加で `const Context&` を受け取る形式も使えます。
両形式に対応する場合は4引数形式が優先されます。関数オブジェクトは判定のたびに
構築され、`bool` に変換できる値を返す必要があります。ガードを省略すると常に成立します。

同じ遷移元とイベントに複数の遷移を定義すると、定義順に評価し、
最初にガードが成立した遷移だけを実行します。無条件の遷移を先に置くと、
後続の同じ遷移元・イベントの候補には到達しません。

どちらのガードも構築や判定が例外を送出した場合、例外は伝播しますが、
マシンは現在状態のまま使用できます。遷移ガードの場合、Exit / Entry は実行されず、
後続の遷移候補も評価されません。ガード中の同一マシンへの再入は
`std::logic_error` となります。ガード自身が行った外部への副作用は巻き戻せないため、
判定以外の処理は避けてください。

## 状態中の Action

`execute_action<State, Action, Guard>()` は、明示的に呼ばれたとき、
指定された状態が現在の状態で、ガードが成立していれば Action を実行します。
状態やガードが一致しなければ `false` を、Action を実行した場合は `true` を
返します。呼び出しによって状態は変わらず、Entry / Exit も実行されません。
条件が成立している間は何度でも呼び出せます。

```cpp
struct ReportOn {
    void operator()(On& state, LampContext& context) const {
        context.get<OnStrategy>().on_action(state, context);
    }
};

struct LoggingEnabled : ssm::ActionGuardBase<On, LampContext> {
    bool CanAct(const On&, const LampContext& context) const override {
        return context.get<Lamp>().is_logging_enabled();
    }
};

LoggingEnabled guard;
const ssm::ActionGuardBase<On, LampContext>& guard_ref = guard;
bool executed = machine.execute_action<On, ReportOn>(guard_ref);
```

`ActionGuardBase` の参照は呼び出し中のみ使用され、マシンには保存されません。
共有オブジェクトがない場合は `ActionGuardBase<On>` とし、`CanAct()` の最後の引数を
省略します。従来の `execute_action<On, ReportOn, LoggingEnabled>()` のような
関数オブジェクト型のガードも引き続き使えます。

Action は既定構築可能な関数オブジェクトで、実行時に毎回新しく構築されます。
関数オブジェクト型のガードは条件の確認時に毎回構築されます。
Action は `State&`、ガードは `const State&` を受け取ります。
共有オブジェクトがある場合、Action は追加で `Context&`、関数オブジェクト型の
ガードは追加で `const Context&` を受け取る形式も使えます。両方の形式に対応する
関数オブジェクトでは、共有オブジェクトを渡す形式が優先されます。関数オブジェクト型の
ガードの返り値は `bool` に変換可能である必要があります。
ガードを省略すると常に成立します。

指定された状態が現在状態でない場合、ガードは評価されません。ガード不成立の場合、
Action は構築も実行もされません。Action 自体の例外は、ほかのコールバックと同じく
マシンを故障状態にします。遷移時の Action と遷移の Action ガードは廃止しました。
旧形式の `Transition<Source, Event, Target, Action, Guard, ActionGuard>` は
新形式の遷移定義と `execute_action()` の明示的な呼び出しに書き換えてください。

## 状態の処理を Strategy に委譲する

`SMStrategyBase<State, Context>` は `on_entry()`、`on_exit()`、`on_action()` を
持つ純粋仮想インターフェースです。状態や Action が明示的に委譲します。
状態マシンが Strategy を自動で検索・実行するわけではなく、既存の
`StateBase` や Action を使う方法も引き続き利用できます。

練習用の `tests/mytest_main.cpp` では、状態・コンテキストを前方宣言し、
各状態に対応する Strategy の基底型を作ります。

```cpp
struct Off;
struct On;
struct LampContext;
using OffStrategy = ssm::SMStrategyBase<Off, LampContext>;
using OnStrategy = ssm::SMStrategyBase<On, LampContext>;

struct LampContext : ssm::SMContextBase<Lamp, PowerSupply, OffStrategy, OnStrategy> {
    using ssm::SMContextBase<Lamp, PowerSupply, OffStrategy, OnStrategy>::SMContextBase;
};
```

`Off` の Entry / Exit は `context_.get<OffStrategy>()` を通じて委譲し、
具体的なランプ操作は `LampOffStrategy` に記述します。`On` と `LampOnStrategy`
も同様です。点灯中の `ReportOn` は `OnStrategy::on_action()` に委譲し、
従来どおり `execute_action<On, ReportOn>(guard)` で明示的に実行します。
Action ガードが不成立、または `On` が非アクティブの場合は委譲されません。

Strategy の具象オブジェクトは呼び出し側で作り、コンテキストのコンストラクターに
渡します。コンテキストは所有しないため、ランプ・電源と同様に
**Strategy もマシンとコンテキストより長く生存**させてください。
処理を差し替えるには、同じ基底型を実装する別の Strategy をコンテキスト作成時に
渡します。作成後に参照先を変更する API はありません。
Strategy の例外は既存の Entry / Exit / Action と同様に伝播し、
マシンは故障状態になります。

## 状態と Action でオブジェクトを共有する

既存のオブジェクトを複数の状態から使う場合、`StateMachine` の第4テンプレート
引数にその型を指定し、マシンのコンストラクターにオブジェクトを渡せます。
各状態は、指定型の参照を受け取るコンストラクターを持つ必要があります。

複数のオブジェクトをまとめたい場合は、`SMContextBase` を継承して型を列挙します。
`SMContext` 別名を直接使用することもできます。
次は共有の仕組みだけを示す例です。練習用コードの `LampContext` には
これに加えて各状態の Strategy も含まれます。

```cpp
struct LampContext : ssm::SMContextBase<Lamp, PowerSupply> {
    using ssm::SMContextBase<Lamp, PowerSupply>::SMContextBase;
};

Lamp lamp;
PowerSupply power;
LampContext context(lamp, power);
context.get<Lamp>().turn_on();        // 型でアクセス
context.get<1>().set_power_available(true); // インデックスでもアクセス可能
```

型でアクセスする場合は、その型がコンテキストに一度だけ含まれる必要があります。
同じ型を複数登録する場合は `get<0>()` のようにインデックスを使用してください。
`const` コンテキストからの `get()` は const 参照を返します。
コンテキストは参照先を所有しません。**参照先、コンテキスト、マシンの順に作り、
マシンが先に破棄されるようにしてください。** 一時オブジェクトは登録できません。
コンテキストの代入は参照先の意図しない書き換えを防ぐため禁止しています。
コピーやムーブで作ったコンテキストも、同じオブジェクトを参照します。
`SMContextBase` のデストラクターは非仮想なので、基底ポインター経由で派生型を
削除しないでください。

次は単一の共有オブジェクトをそのまま使う既存の方法です。

```cpp
class Lamp {
public:
    void turn_on() { /* ランプを点灯 */ }
    void turn_off() { /* ランプを消灯 */ }
    void report_on() { /* 点灯中の状態を記録 */ }
};

struct SwitchOn : ssm::EventBase {};
struct SwitchOff : ssm::EventBase {};

struct Off : ssm::StateBase {
    explicit Off(Lamp& lamp) : lamp_(lamp) {}
    void on_entry() override { lamp_.turn_off(); }
private:
    Lamp& lamp_;
};

struct On : ssm::StateBase {
    explicit On(Lamp& lamp) : lamp_(lamp) {}
    void on_entry() override { lamp_.turn_on(); }
private:
    Lamp& lamp_;
};

struct ReportOn {
    void operator()(On&, Lamp& lamp) const {
        lamp.report_on();
    }
};

using Machine = ssm::StateMachine<
    Off, std::tuple<Off, On>,
    std::tuple<ssm::Transition<Off, SwitchOn, On>,
               ssm::Transition<On, SwitchOff, Off>>,
    Lamp>;

Lamp lamp;              // マシンより先に作る
Machine machine(lamp);  // 全状態と Action が同じ lamp を参照する
machine.start();
machine.process_event(SwitchOn{});
machine.execute_action<On, ReportOn>();
```

オブジェクトは呼び出し側が所有します。**状態マシンとその状態が破棄されるまで
オブジェクトを生存させてください。** 一時オブジェクトは渡せませんが、
参照先の寿命はコンパイラーでは完全に保証できません。各状態のコンストラクターは
マシンの構築時に呼び出されます。構築順序に依存しないようにしてください。

動作を確認できる例は `tests/mytest_main.cpp` にあります。

## トレース

フラット型と階層型の両方で、呼び出し側が所有する `TraceSink` を登録すると、
処理の進行を同期コールバックで受け取れます。初期状態では無効です。
以下は上記の `Machine` に登録する例です。

```cpp
#include <SimpleStateMachine/StateMachine.hpp>
#include <cstdio>

namespace ssm = SimpleStateMachine;

struct ConsoleTrace : ssm::TraceSink {
    bool output_failed = false;

    void on_trace(const ssm::TraceRecord& record) noexcept override
    {
        const auto text = [](std::string_view value) {
            return value.empty() ? "" : value.data();
        };
        if (std::fprintf(stderr, "kind=%d event=%.*s state=%.*s transition=%zu\n",
                         static_cast<int>(record.kind),
                         static_cast<int>(record.event.size()), text(record.event),
                         static_cast<int>(record.state.size()), text(record.state),
                         record.transition_index) < 0) {
            output_failed = true;
        }
    }
};

ConsoleTrace sink;           // 登録中はマシンより長く生存させる
Machine machine;
machine.set_trace_sink(&sink);
machine.start();
machine.process_event(SwitchOn{});
machine.set_trace_sink(nullptr);
if (sink.output_failed) {
    // 呼び出し側で出力エラーを処理する
}
```

`TraceKind` はイベント受信・処理済み／未処理、ガード成立／不成立、
遷移選択・競合による見送り、状態の Exit / Entry、Action を識別します。
`TraceRecord` には該当するイベント・遷移元・遷移先・状態・Action の型名と、
状態／ノード一覧および遷移表におけるインデックスが入ります。
該当しないインデックスは `TraceRecord::npos`、該当しない名前は空です。
ガードの結果は明示的 Action のガードにも出力されます。ガードを省略した場合の
常時成立ガードも通知します。

遷移選択は**選択時点**の通知であり、実行完了を意味しません。特に直交リージョンでは、
後続のガードが例外を送出すると、選択済みの遷移も実行されません。
Exit / Entry / Action の通知は対応する処理の**直前**に出力します。
例外が発生した場合は既存の例外処理を維持し、処理完了通知は出力されません。
トレース自体には例外情報は含まれません。

型名は GCC・Clang・MSVC のコンパイラ固有機能を使い、名前空間やテンプレート引数を
含むことがあります。対応しないコンパイラなどでは名前が空になる場合があります。
インデックスはマシン定義内の識別に使用でき、定義順を変更すると変わります。
`std::string_view` の型名は静的ストレージを参照しますが、`TraceRecord` の参照自体は
コールバック中のみ有効です。保存する場合はレコードをコピーしてください。

Sink はマシンから所有されません。登録解除まで生存させてください。
`on_trace()` は `noexcept` で実装し、出力失敗は Sink 側で記録・処理してください。
例外が `noexcept` を越えるとプログラムは終了します。コールバック中の同一マシンへの
再入・Sink の変更は禁止です。また、トレースが振る舞いを変えないよう、
ガードやコンテキストを変更しないでください。同じ Sink を複数マシンや外部コードで
共有する場合の同期は呼び出し側の責任です。
階層型での通知順は[階層型 README](../HierarchyStateMachineCore/README.md)を参照してください。

## スレッド間の同期と状態の読み取り

フラット型と階層型の両方で、同一マシンに対する公開操作は内部の
`std::recursive_mutex` で直列化されます。`start()`、`stop()`、`process_event()`、
`execute_action()`、状態の問い合わせ、トレース Sink の登録・解除が対象です。
Entry / Exit、ガード、Action、トレースの各コールバックもロック中に実行されます。
別スレッドからの呼び出しは実行中の操作が完了するまで待機しますが、
複数スレッド間の実行順や公平性は保証されません。

状態の具体的なデータを他スレッドから安全に読むには、
`with_active_state<State>()` のコールバック内で必要な値をコピーします。
例えば `On` に `int brightness` が定義されている場合：

```cpp
int brightness = 0;
const bool active = machine.with_active_state<On>([&](const On& state) {
    brightness = state.brightness;
});
// active が true の場合、brightness は読み取り時点の値。
```

状態が非アクティブならコールバックは呼ばれず `false` が返ります。
開始前・故障後・同一マシンへの再入時は `std::logic_error` です。
コールバックの例外は伝播しますが、マシンは故障状態になりません。
コールバックは `void` を返し、受け取った参照やポインターを保存してはいけません。
複数の値が必要なら同じコールバック内でコピーしてください。

従来の `current_state()` や階層型の `state_at()`、`active_state_at()`、
`active_state<State>()` が返す参照は、**取得後の利用までは保護されません**。
並行更新の可能性がある場合は `with_active_state()` を使うか、
参照の利用を含むすべての関連操作を呼び出し側の共通ロックで保護してください。
`is_active()` などの値も呼び出し時点の結果であり、次の操作まで状態が変わらないことは
保証しません。複数の独立した問い合わせは一括のスナップショットではありません。

マシン外でアクセスする Context、イベント、ガード、Strategy、Sink などの共有データは
自動では保護されません。必要な同期と、参照先やマシン自体の寿命は呼び出し側で管理し、
使用中にマシンを破棄しないでください。コールバック中に同じマシンを呼ぶ別スレッドの
完了を待つことや、外部ロックとマシンのロックを逆順で取得することは
デッドロックにつながるため避けてください。CMake ターゲットを利用する場合、
必要なスレッド設定は `Threads::Threads` を通じて伝播します。

## 制約と今後の課題

- フラットな状態のみをサポートします。親子状態、イベント伝播、階層をまたぐ
  遷移、内部遷移は未実装です。
- フラット型ではイベントキュー、Deferred Event、History、Orthogonal Region は未実装です。
- 階層化時にはイベント探索と、共通祖先に基づく Entry / Exit 順序を設計し、
  公開 API と状態の保持方法への影響を評価する必要があります。
- Doxygen コメントを公開ヘッダーに記載しています。親プロジェクトの
  `Doxyfile` でも公開ヘッダーを入力対象に含みます。
