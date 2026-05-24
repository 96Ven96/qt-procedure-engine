# Qt Task Procedure Engine

A header-only **C++20/Qt** framework for executing graphs of stateful tasks
as a single procedure. Tasks are connected by **dependencies** (must-finish-
before relationships) and by **next-step edges** (then-do-this relationships);
the engine drives them through their lifecycle, tracks per-state buckets
(active / suspended / blocked / failed), and reports back via Qt signals.

This is the kind of building block you typically need in:

- **industrial automation** — sequencing steps of a measurement, calibration,
  or batch cycle, with timeouts, retries and operator-confirmation pauses;
- **robotics** — coordinating perception, planning, actuation pipelines that
  share resources and must wait on each other;
- **workflow / RPA tools** — running user-described task flows where each step
  can succeed, fail, time out or require human intervention;
- **data pipelines** — orchestrating ETL steps with cross-step dependencies
  and per-step retry policies;
- **CI/CD-like job runners** — anything where "task A and B must finish
  before C runs, and if D times out the whole branch is halted".

---

## Why it might be interesting to you

A lot of projects need *something* like this and end up rolling a bespoke
solution every time — usually as a giant `switch` over an enum, with
ad-hoc bookkeeping for which steps already ran. This library packages the
recurring pattern as a small, type-safe API.

Two concrete design choices set it apart from a generic state machine:

### 1. The "I/O" is a Qt signal, not a function call

Every transition (succeeded, failed, timed out, blocked) is a Qt signal.
That makes the engine **directly composable** with existing Qt code:
GUIs, network layers, hardware abstraction layers — anything that already
speaks signals. Success and failure can be wired to *external* signals of
*external* objects with a one-liner, optionally guarded by a runtime
validator.

### 2. The procedure can be data-driven

Because tasks are constructed at runtime and the graph is just three
pointer lists `(tasks, startingTasks, endingTasks)`, the **whole
procedure can be described in an external format** — JSON, YAML, a
visual editor, a domain-specific language — and turned into an executable
graph by a thin converter layer.

In practice this turns the library into a kind of **functional API for
end-users**: a domain expert can describe a procedure declaratively (e.g.,
in a JSON file with task ids, dependencies, timeouts, and next-step lists)
and the engine runs it. The user *programs the system without writing C++*.
The library ships the engine; you provide the converter for whatever
description format suits your domain.

A real-world JSON converter is **not included** here because the one I
wrote is tied to a specific business domain. The architecture, however,
explicitly supports this pattern — see the EXAMPLES file.

---

## File overview

The repository ships three core headers, one small implementation file,
and the umbrella include of the companion template-utilities library.

| File | Role |
|---|---|
| [`operation_task.h`](operation_task.h) | `OperationTask` — single node of the graph; state machine, dependencies, success/failure binding |
| [`operation_procedure.h`](operation_procedure.h) | `OperationProcedure` — owns a task graph and orchestrates it |
| [`procedure_manager.h`](procedure_manager.h) / [`procedure_manager.cpp`](procedure_manager.cpp) | `ProcedureManager` — keyed collection of procedures with a single-selection model |

### `OperationTask`

Ten-state lifecycle: `Idle`, `WaitingForStart`, `Running`, `Succeeded`,
`Failed`, `Blocked`, `Suspended`, `Aborted`, `BlockedFromDependencies`,
`Timeout`.

Features:

- Optional **timeout** (`setTimeoutMs`) backed by a `QTimer`.
- Optional **start delay** for staggered fire patterns.
- **Blocking** semantics: a blocking task that fails halts the whole chain.
- **Wait-after-completed** semantics: pause the chain after success until
  external code calls `goOn()`.
- **Dependencies** with **cycle detection** (`dependFrom` walks the graph
  with a visited set).
- **Configurable success/failure binding**: connect external Qt signals
  to the task's internal completion path, optionally gated by a validator
  callable. Bindings are type-checked at compile time through the
  `BinderConcept` / `Traits` concepts in `OperationTaskNs`.
- Variadic, tuple-based configuration: register many bindings at once
  with `setBindSucceedLogicFromTuple` / `setBindFailedLogicFromTuple`.

### `OperationProcedure`

Owns the full task set (via Qt parent ownership) plus two distinguished
sub-lists:

- `startingTasks` — the tasks that fire on `start()`,
- `endTasks` — the tasks whose `wasProcessed()` triggers procedure
  completion.

Tracks all tasks in **four buckets**: active, suspended, blocked, failed.
Transitions are managed by a single `toRightTracker` that reads the task's
state and moves it to the correct bucket. Connections to per-task signals
are batched through a constexpr `(signal, slot)` tuple so adding a new
transition trigger is a one-liner.

### `ProcedureManager`

Keyed collection of procedures with a single-selection model. Provides
add / replace / remove operations in two compile-time flavours
(`NotContained4Sure` / `Contained4Sure`) that skip redundant containment
checks on the fast path, and an `Emit` template parameter that lets the
caller batch operations into a single signal emission.

---

## Quick taste

A workflow with three tasks: a setup, a check that depends on it, and a
cleanup that runs whether the check succeeds or fails. Real-world usage
lives in [EXAMPLES.md](EXAMPLES.md).

```cpp
auto* setup   = new OperationTask;
setup->setId(1);
setup->setStartLogic([] { /* do setup */ return std::optional{true}; });

auto* check   = new OperationTask;
check->setId(2);
check->setDependencies({setup});
check->setStartLogic([] { /* run check */ return std::optional{true}; });

auto* cleanup = new OperationTask;
cleanup->setId(3);
cleanup->setIsBlocking(false); // run even if upstream failed

setup->setNextStep({check});
check->setNextStep({cleanup});

OperationProcedure proc(
    /* tasks         */ {setup, check, cleanup},
    /* tasksForStart */ {setup},
    /* tasksForEnd   */ {cleanup});

QObject::connect(&proc, &OperationProcedure::procedureCompleted,
                 [] { qDebug() << "done"; });

proc.start();
```

---

## Bug fixes and refactor

This codebase was used internally on a real Qt project; the public
release is a **cleaned-up rewrite** of that code. Notable changes:

- Translated all comments and identifiers from Italian to English.
- Renamed typo'd identifiers in the public surface
  (`OptionlTaskList` → `OptionalTaskList`, `BlockedFromDependecies` →
  `BlockedFromDependencies`, `enbleConnection…` → `enableConnection…`,
  `acivieRuntimeConnection` → `activateRuntimeConnection`, `procedureOvered`
  → `procedureCompleted`).
- Fixed a logic-inversion bug in `ProcedureManager::addProcedure(const
  ProcedureAndNamePair&)` that caused a null-deref on the happy path.
- Fixed a missing template argument in `OperationTask::goOn<false>()`.
- Made the discarded-branch `static_assert` template-parameter-dependent
  so it compiles under C++23 strict mode.
- Closed a latent compile-error path in `setOptionalTaskList` (missing
  `else`).
- Moved a redundant `m_activeTask.clear()` out of a for-loop in
  `OperationProcedure::reset()`.

The library now compiles cleanly with GCC 12+, Clang 15+ and MSVC 19.30+
under C++20.

---

## Dependencies

- **Qt 5.15+ or Qt 6.x** — `QObject`, `QTimer`, `QHash`, `QList`.
- The companion utilities header [TemplateHelper](https://github.com/96Ven96/cpp-template-toolkit)
  is included for namespace helpers (`QtSupportHelperNs::set_value`,
  `QtSupportHelperNs::toggleConnection`, `ConversionTypesNs::objectPtr`,
  `FunctionTraitsNs::*`, `QtConceptNs_::*`, `TypesHelperNs::*`). Drop the
  headers into your include path; no build step required.
- **C++20** for concepts.

Drop the four files into your project, include `procedure_manager.h` (or
just `operation_procedure.h` / `operation_task.h` if you don't need the
manager layer), and you're set.

---

## What's intentionally *not* there

A few choices that are deliberate, not omissions:

- **Mutable getters bypass invariants.** Methods like
  `OperationTask::nextTask()` return non-const references; the caller
  *can* mutate the list outside of `setNextStep`. This is by design —
  the library trusts the programmer and does not wrap every internal
  member in a "safe" facade. If you want a setter contract, use the
  setter; if you want raw access, take it. Caveat emptor.
- **No thread safety.** Like most QObject-based code, everything runs on
  the thread that owns the object. Cross-thread interaction needs the
  usual Qt patterns (`QueuedConnection`, `moveToThread`).
- **No persistence layer.** The engine knows nothing about saving or
  loading procedures; that's intentional, so the same engine can be
  driven by JSON, YAML, a GUI editor, an SQLite blob, or a hard-coded
  builder.

---

## License

Released under the [MIT License](LICENSE) — free to use, modify, and
redistribute, including in commercial and closed-source projects.

---

## Contact

- GitHub — [@96Ven96](https://github.com/96Ven96)
- LinkedIn — [Leonardo Rossi](https://www.linkedin.com/in/leonardo-rossi-262641203)
