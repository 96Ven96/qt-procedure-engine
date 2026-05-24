# Examples

This file walks through realistic usage of the Qt Task Procedure Engine.
The README explains *what* the library is; this file shows *how* to use it.

All examples assume:

```cpp
#include "procedure_manager.h"
```

which transitively brings in `operation_procedure.h` and `operation_task.h`.

---

## 1. A linear pipeline of three tasks

A typical "fetch → process → publish" pipeline. Tasks are wired with
`setNextStep`; each task runs only after the previous one has succeeded.

```cpp
auto* fetch = new OperationTask;
fetch->setId(1);
fetch->setTimeoutMs(5000);                   // 5-second timeout
fetch->setStartLogic([] {
    bool ok = downloadRemoteData();
    return std::optional{ok};
});

auto* process = new OperationTask;
process->setId(2);
process->setStartLogic([] {
    bool ok = transformLocalData();
    return std::optional{ok};
});

auto* publish = new OperationTask;
publish->setId(3);
publish->setStartLogic([] {
    bool ok = pushToServer();
    return std::optional{ok};
});

fetch  ->setNextStep({process});
process->setNextStep({publish});

OperationProcedure proc(
    /* tasks         */ {fetch, process, publish},
    /* tasksForStart */ {fetch},
    /* tasksForEnd   */ {publish});

QObject::connect(&proc, &OperationProcedure::procedureCompleted,
                 [] { qInfo() << "Pipeline finished successfully"; });
QObject::connect(&proc, &OperationProcedure::errorOccured,
                 [](const OperationTask* where) {
                     qWarning() << "Failed at task" << where->idStr();
                 });

proc.start();
```

The procedure is finished when `publish->wasProcessed()` returns true.

---

## 2. Branching, non-blocking cleanup, and on-failed chains

A more realistic workflow has multiple branches and cleanup logic that
runs *whether or not* the main path succeeds.

```text
                  ┌── verify  ──┐
   prepare ───────┤              ├── notify
                  └── transform ─┘

   cleanup  (always runs, non-blocking)
```

```cpp
auto* prepare   = new OperationTask;  prepare  ->setId(10);
auto* verify    = new OperationTask;  verify   ->setId(11);
auto* transform = new OperationTask;  transform->setId(12);
auto* notify    = new OperationTask;  notify   ->setId(13);
auto* cleanup   = new OperationTask;  cleanup  ->setId(99);

// cleanup runs even if the rest of the chain fails
cleanup->setIsBlocking(false);

// branching after prepare
prepare->setNextStep({verify, transform});

// notify waits for BOTH verify and transform
notify->setDependencies({verify, transform});
verify   ->setNextStep({notify});
transform->setNextStep({notify});

// run cleanup if anything fails along the way
prepare  ->setOnTaskFailedLogic({cleanup});
verify   ->setOnTaskFailedLogic({cleanup});
transform->setOnTaskFailedLogic({cleanup});

OperationProcedure proc(
    {prepare, verify, transform, notify, cleanup},
    {prepare},
    {notify, cleanup});
```

The dependency on `{verify, transform}` ensures `notify` only fires once
both upstream tasks are processed; the dependency graph is validated at
construction (`Q_ASSERT(isValidTaskSetup(...))`) and circular dependencies
are detected by `OperationTask::dependFrom`.

---

## 3. Wiring tasks to external Qt signals

The classic state-machine pattern is "this task is done when external
event X happens". `setBindSucceedLogic` / `setBindFailedLogic` connect
external signals to the task's internal success/failure path:

```cpp
// A long-running download orchestrated externally:
//   - succeeded when downloader emits finished() AND the file passes
//     verifyChecksum()
//   - failed when downloader emits error()

auto* download = new OperationTask;
download->setId(20);
download->setTimeoutMs(30000);

// Success path: bound to FileDownloader::finished, gated by a validator
download->setBindSucceedLogic<&FileDownloader::finished>(
    downloaderInstance,
    [] { return verifyChecksum(); });            // nullary bool validator

// Failure path: bound to FileDownloader::error, no validator
download->setBindFailedLogic<&FileDownloader::error>(
    downloaderInstance,
    OperationTask::NoValidator);

// The task itself does not start any work — the external object does.
// The StartLogic just signals "no synchronous work to do, please wait
// for the external signals":
download->setStartLogic([] { return std::nullopt; });
```

The validator can be:

- `nullptr` (or `OperationTask::NoValidator`) → no validation, just
  forward the signal;
- a `bool()` callable → gates the emission;
- a callable with the *same argument list as the signal* → receives the
  signal's arguments and decides whether to fire.

The validator's signature is checked at compile time via the
`BinderConcept::ValidLogicBinder` concept.

---

## 4. Configuring many bindings at once

When a task can succeed via several different signals, use
`setBindSucceedLogicFromTuple` with a tuple of `BindingLogic` values:

```cpp
using OperationTaskNs::Helper::BindingLogic;

auto bindings = std::make_tuple(
    BindingLogic<&Sensor::reading, Sensor*, std::nullptr_t>{
        sensorA, OperationTask::NoValidator },
    BindingLogic<&Sensor::reading, Sensor*, decltype([](int v){ return v > 0; })>{
        sensorB, [](int v) { return v > 0; } }
);

auto* multiTask = new OperationTask;
multiTask->setBindSucceedLogicFromTuple(bindings);
```

The tuple is unpacked via a variadic fold expression internally
(`appendBindLogics`), and each element is type-checked against the
`Traits::IsBindingLogicTuple` concept.

---

## 5. Multiple procedures with `ProcedureManager`

A `ProcedureManager` keeps named procedures and tracks one as the
current selection:

```cpp
ProcedureManager mgr;

mgr.addProcedure({
    {makeStartupProcedure(),    "Startup"},
    {makeMaintenanceProcedure(),"Maintenance"},
    {makeShutdownProcedure(),   "Shutdown"}
});

QObject::connect(&mgr, &ProcedureManager::selectedProcedureChanged,
                 [&mgr] {
                     if (mgr.hasSelection())
                         qInfo() << "Active:" << mgr.selectedProcedureName();
                 });

mgr.selectProcedure("Startup");
mgr.selectedOperationProcedure()->start();
```

The template parameters `NotContained4Sure` and `Emit` let you batch
adds without redundant containment checks and without firing one signal
per insertion:

```cpp
constexpr bool NotContained = true;
constexpr bool EmitOnce     = true;
mgr.addProcedure<NotContained, EmitOnce>(bigList);
```

---

## 6. Data-driven procedures — the "user-programmable" angle

Because a procedure is just a `(tasks, start, end)` triplet of task
pointers, **any external description format** can drive the engine.
This snippet sketches a conversion from a JSON-like description; in a
real project you would use `QJsonDocument` or any other parser.

```cpp
struct TaskDescription {
    OperationTask::IdT id;
    std::optional<quint16> timeoutMs;
    std::optional<quint16> startDelayMs;
    bool isBlocking = true;
    QList<OperationTask::IdT> dependencies;
    QList<OperationTask::IdT> nextSteps;
};

struct ProcedureDescription {
    QString name;
    QList<TaskDescription> tasks;
    QList<OperationTask::IdT> start;
    QList<OperationTask::IdT> end;
};

OperationProcedure* buildProcedure(const ProcedureDescription& desc) {
    // Pass 1: create empty tasks indexed by id.
    QHash<OperationTask::IdT, OperationTask*> byId;
    for (const auto& t : desc.tasks) {
        auto* task = new OperationTask;
        task->setId(t.id);
        task->setIsBlocking(t.isBlocking);
        if (t.timeoutMs)    task->setTimeoutMs(*t.timeoutMs);
        if (t.startDelayMs) task->setStartDelayMs(*t.startDelayMs);
        byId.insert(t.id, task);
    }

    // Pass 2: wire dependencies and next-steps (now that all ids exist).
    auto resolve = [&](const QList<OperationTask::IdT>& ids) {
        OperationTask::TaskList list;
        list.reserve(ids.size());
        for (auto id : ids) list.append(byId.value(id));
        return list;
    };
    for (const auto& t : desc.tasks) {
        auto* task = byId.value(t.id);
        if (!t.dependencies.isEmpty()) task->setDependencies(resolve(t.dependencies));
        if (!t.nextSteps   .isEmpty()) task->setNextStep   (resolve(t.nextSteps));
    }

    // Pass 3: assemble the procedure.
    OperationTask::TaskList all      = byId.values();
    OperationTask::TaskList starting = resolve(desc.start);
    OperationTask::TaskList ending   = resolve(desc.end);
    return new OperationProcedure(desc.name, all, starting, ending);
}
```

That's the "**functional programming for end-users**" angle the README
mentions: once the conversion layer exists, a domain expert can describe
a complete procedure in JSON / YAML / a visual editor and the engine
runs it. The C++ code never changes.

For most domains the conversion layer is 100–300 lines and is the
**only** project-specific code you need on top of the engine.

---

## 7. Inspecting state at runtime

Every `OperationProcedure` exposes its tracking buckets directly:

```cpp
qInfo() << "active   :" << proc.activeTaskCount();
qInfo() << "suspended:" << proc.suspendedTaskCount();
qInfo() << "blocked  :" << proc.blockedTaskCount();
qInfo() << "failed   :" << proc.failedTaskCount();

for (auto* t : std::as_const(proc.failedTaskC())) {
    qWarning() << "Failed task:" << t->idStr();
}
```

`OperationTaskNs::Utils::filterTasks` gives a lazy view over a container
of tasks for an arbitrary predicate:

```cpp
using OperationTaskNs::Utils::filterTasks;

auto suspended = filterTasks<&OperationTask::isSuspended>(proc.taskC());
for (auto* t : suspended) {
    qInfo() << "Suspended:" << t->idStr();
    t->resume(); // or goOn<false>() to skip verification
}
```

---

## What to read next

- The header documentation in [operation_task.h](operation_task.h) for
  the full binding-logic concept hierarchy.
- The `signalSlotForTaskEndConnection` tuple in
  [operation_procedure.h](operation_procedure.h) for an example of using
  a constexpr tuple to batch Qt connections.
- The `addProcedure` / `replaceProcedure` overloads in
  [procedure_manager.h](procedure_manager.h) for the compile-time
  "fast path" pattern (`NotContained4Sure` / `Contained4Sure`).
