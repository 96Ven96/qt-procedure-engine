#pragma once

#include <ranges>
#include <unordered_set>

#include <QObject>
#include <QHash>
#include <QList>
#include <QString>

#include <template_defines.h>
#include "operation_task.h"

/**
 * @brief A directed graph of OperationTask nodes, executed as a single procedure.
 *
 * An OperationProcedure owns a set of tasks and tracks them through their
 * lifecycle in four hash buckets (active, suspended, blocked, failed). The
 * caller declares:
 *  - the full set of tasks (@p tasks),
 *  - the starting front (@p tasksForStart — the tasks that fire on procedure
 *    start),
 *  - the ending front (@p tasksForEnd — the tasks whose completion signals
 *    "procedure done").
 *
 * The procedure validates that the two fronts are subsets of the full set and
 * that pointer-identity is unique across all three lists.
 *
 * @todo Add a validator that detects dead-locks inside the dependency graph.
 */
class OperationProcedure : public QObject
{
    Q_OBJECT

public:

    using TaskList = OperationTask::TaskList;
    using TaskHash = QHash<qintptr, OperationTask*>;

    /// @brief Stable hash key for tracking task pointers.
    [[nodiscard]] static qintptr asHashKey(OperationTask* task) noexcept {
        return reinterpret_cast<qintptr>(task);
    }

    /// @brief Validates the (tasks, start, end) triplet for construction.
    [[nodiscard]] static bool isValidTaskSetup(const TaskList& tasks,
                                                const TaskList& tasksForStart,
                                                const TaskList& tasksForEnd) noexcept
    {
        return !tasks.isEmpty() && !tasksForStart.isEmpty() && !tasksForEnd.isEmpty()
            && isSubset(tasks, tasksForStart) && isSubset(tasks, tasksForEnd)
            && uniqueTaskIdentify(tasks)
            && TypesHelperNs::isUniquePointerContainer(tasks)
            && TypesHelperNs::isUniquePointerContainer(tasksForStart)
            && TypesHelperNs::isUniquePointerContainer(tasksForEnd);
    }

    /// @brief Lifecycle states of an OperationProcedure.
    enum class State {
        Idle,
        Running,
        Suspended,
        PartialBlocked,
        Failed,
        Completed
    };

    explicit OperationProcedure(const TaskList& tasks,
                                 const TaskList& tasksForStart,
                                 const TaskList& tasksForEnd,
                                 QObject* parent = nullptr)
        : QObject{parent}, m_task{tasks}, m_startingTask{tasksForStart}, m_endTask{tasksForEnd}
    {
        Q_ASSERT(isValidTaskSetup(m_task, m_startingTask, m_endTask));
        QtSupportHelperNs::assignOwnership(m_task, this);
    }

    explicit OperationProcedure(QString name,
                                 const TaskList& tasks,
                                 const TaskList& tasksForStart,
                                 const TaskList& tasksForEnd,
                                 QObject* parent = nullptr)
        : QObject{parent}, m_task{tasks}, m_startingTask{tasksForStart},
          m_endTask{tasksForEnd}, m_name{std::move(name)}
    {
        Q_ASSERT(isValidTaskSetup(m_task, m_startingTask, m_endTask));
        QtSupportHelperNs::assignOwnership(m_task, this);
    }

    // Tasks are parented to this object via assignOwnership — Qt's parent/child
    // mechanism handles their destruction. Manual deletion here would
    // double-delete.
    ~OperationProcedure() override = default;

    // -------------------------------------------------------------------------
    // Getters
    // -------------------------------------------------------------------------

    [[nodiscard]] const QString& name() const noexcept { return m_name; }

    // -- const
    [[nodiscard]] const TaskList& taskC() const noexcept          { return m_task; }
    [[nodiscard]] const TaskList& startingTaskC() const noexcept  { return m_startingTask; }
    [[nodiscard]] const TaskList& endTaskC() const noexcept       { return m_endTask; }
    [[nodiscard]] const TaskHash& activeTaskC() const noexcept    { return m_activeTask; }
    [[nodiscard]] const TaskHash& suspendedTaskC() const noexcept { return m_suspendedTask; }
    [[nodiscard]] const TaskHash& blockedTaskC() const noexcept   { return m_blockedTask; }
    [[nodiscard]] const TaskHash& failedTaskC() const noexcept    { return m_failedTask; }

    // -- mutable
    [[nodiscard]] TaskList& task() noexcept          { return m_task; }
    [[nodiscard]] TaskList& startingTask() noexcept  { return m_startingTask; }
    [[nodiscard]] TaskList& endTask() noexcept       { return m_endTask; }
    [[nodiscard]] TaskHash& activeTask() noexcept    { return m_activeTask; }
    [[nodiscard]] TaskHash& suspendedTask() noexcept { return m_suspendedTask; }
    [[nodiscard]] TaskHash& blockedTask() noexcept   { return m_blockedTask; }
    [[nodiscard]] TaskHash& failedTask() noexcept    { return m_failedTask; }

    // - context
    [[nodiscard]] State state() const noexcept { return m_state; }

    // -- shortcut queries
    [[nodiscard]] std::size_t activeTaskCount() const noexcept    { return m_activeTask.size(); }
    [[nodiscard]] bool hasActiveTask() const noexcept             { return !m_activeTask.isEmpty(); }
    [[nodiscard]] std::size_t suspendedTaskCount() const noexcept { return m_suspendedTask.size(); }
    [[nodiscard]] bool hasSuspendedTask() const noexcept          { return !m_suspendedTask.isEmpty(); }
    [[nodiscard]] std::size_t blockedTaskCount() const noexcept   { return m_blockedTask.size(); }
    [[nodiscard]] bool hasBlockedTask() const noexcept            { return !m_blockedTask.isEmpty(); }
    [[nodiscard]] std::size_t failedTaskCount() const noexcept    { return m_failedTask.size(); }
    [[nodiscard]] bool hasFailedTask() const noexcept             { return !m_failedTask.isEmpty(); }

    // - setters
    void setName(const QString& val) noexcept {
        QtSupportHelperNs::set_value(val, m_name, &OperationProcedure::nameChanged, this);
    }

    // -------------------------------------------------------------------------
    // Procedure-level operations
    // -------------------------------------------------------------------------

    /// @brief Start executing the procedure from the starting front.
    bool start() noexcept;

    /// @brief Reset all tracking state back to Idle.
    void reset() noexcept;

signals:

    void nameChanged();
    void aboutToResetProcedure();
    void stateChanged();
    void errorOccured(const OperationTask* where);
    void procedureCompleted();
    void procedureEdgeBlocked(const OperationTask* where);

private:

    [[nodiscard]] static int assignProcedureId() noexcept {
        static int procedureId = -1;
        return ++procedureId;
    }

    /// @brief Tuple of (signal, slot) pairs used to batch connect/disconnect to a task.
    constexpr static auto signalSlotForTaskEndConnection() noexcept {
        return std::make_tuple(
            std::make_pair(&OperationTask::taskFailed,   &OperationProcedure::onTaskFailed),
            std::make_pair(&OperationTask::taskTimeout,  &OperationProcedure::onTaskFailed),
            std::make_pair(&OperationTask::taskSucceed,  &OperationProcedure::onTaskSucceed),
            std::make_pair(&OperationTask::chainBlocked, &OperationProcedure::onTaskChainBlocked)
            );
    }

    /// @brief Member-function pointers to the three "uncompleted" task buckets.
    constexpr static auto uncompletedTaskMapFn() noexcept {
        return std::to_array({
            &OperationProcedure::suspendedTask,
            &OperationProcedure::blockedTask,
            &OperationProcedure::failedTask
        });
    }

    // Static utilities
    [[nodiscard]] static bool isSubset(const TaskList& omega, const TaskList& subset) noexcept;
    [[nodiscard]] static bool uniqueTaskIdentify(const TaskList& list) noexcept;

    // Tracking
    template <auto HashTaskRefFn, auto ConnectionTaskFn>
    void trackTask(OperationTask* task) noexcept;
    template <auto HashTaskRefFn>
    void trackAsUncompledTask(OperationTask* task) noexcept;
    void trackAsSuspendedTask(OperationTask* task) noexcept { trackAsUncompledTask<&OperationProcedure::suspendedTask>(task); }
    void trackAsBlockedTask(OperationTask* task) noexcept   { trackAsUncompledTask<&OperationProcedure::blockedTask>(task); }
    void trackAsFailedTask(OperationTask* task) noexcept    { trackAsUncompledTask<&OperationProcedure::failedTask>(task); }
    void trackAsActiveTask(OperationTask* task) noexcept    { trackTask<&OperationProcedure::activeTask, &OperationProcedure::connectTo>(task); }

    // State
    template <bool Force = false> void setState(State val) noexcept;
    void toRightTracker(OperationTask* task) noexcept;

    // Connections
    void onStatusChangedForUncompletedWatching() noexcept;

    template <bool Enable>
    void enableConnectionTo(OperationTask* task) noexcept {
        std::apply([=](auto&&... pairs) -> void {
            (..., QtSupportHelperNs::toggleConnection(Enable, task, pairs.first,
                                                       this, pairs.second, Qt::UniqueConnection));
        }, signalSlotForTaskEndConnection());
    }
    void connectTo(OperationTask* task) noexcept    { enableConnectionTo<true>(task); }
    void disconnectTo(OperationTask* task) noexcept { enableConnectionTo<false>(task); }
    template <bool Enable> void enableOnStatusChangeForUncompletedWatching(OperationTask* task) noexcept;

    // Slots
    OperationTask* onTaskEnded(QObject* taskAsObj) noexcept;
    void onTaskSucceed() noexcept       { onTaskEnded(sender()); }
    void onTaskFailed() noexcept        { emit errorOccured(onTaskEnded(sender())); }
    void onTaskChainBlocked() noexcept  { emit procedureEdgeBlocked(onTaskEnded(sender())); }

    // -------------------------------------------------------------------------
    // Instance variables
    // -------------------------------------------------------------------------

    QString m_name;

    TaskList m_startingTask; /*!< Tasks fired at procedure start. */
    TaskList m_endTask;      /*!< Tasks whose completion ends the procedure. */
    TaskList m_task;         /*!< Full list of tasks owned by this procedure. */

    TaskHash m_suspendedTask;
    TaskHash m_blockedTask;
    TaskHash m_failedTask;
    TaskHash m_activeTask;

    State m_state = State::Idle;
};

// -----------------------------------------------------------------------------
// Inline definitions
// -----------------------------------------------------------------------------

inline bool OperationProcedure::start() noexcept
{
    reset();
    setState(State::Running);
    std::size_t failedCount = 0;
    for (OperationTask* task : m_startingTask) {
        connectTo(task);
        if (!task->start()) {
            // disconnect and tracking are handled in onTaskEnded
            ++failedCount;
            continue;
        }
        trackAsActiveTask(task);
    }
    if (failedCount == m_startingTask.size()) {
        setState(State::Failed);
        return false;
    }
    return true;
}

inline void OperationProcedure::reset() noexcept
{
    for (auto* task : m_task) {
        disconnectTo(task);
    }
    m_activeTask.clear();

    constexpr auto TaskMapFnV = uncompletedTaskMapFn();
    for (auto taskMapFn : TaskMapFnV) {
        TaskHash& hash = std::invoke(taskMapFn, this);
        auto taskList = hash.values();
        for (OperationTask* task : taskList) {
            constexpr bool Enable = false;
            enableOnStatusChangeForUncompletedWatching<Enable>(task);
        }
        hash.clear();
    }
    constexpr bool Force = true;
    setState<Force>(State::Idle);
}

inline bool OperationProcedure::isSubset(const TaskList& omega, const TaskList& subset) noexcept
{
    return std::ranges::all_of(subset, [&omega](const OperationTask* task) -> bool {
        return omega.contains(task);
    });
}

inline bool OperationProcedure::uniqueTaskIdentify(const TaskList& list) noexcept
{
    std::unordered_set<const OperationTask*> taskSet;
    std::unordered_set<int> taskIdSet;
    for (const OperationTask* task : list) {
        if (taskSet.contains(task)) {
            return false;
        }
        taskSet.insert(task);
        if (taskIdSet.contains(task->id())) {
            fprintf(stderr, "Task id assigned to multiple tasks\n");
        }
        taskIdSet.insert(task->id());
    }
    return true;
}

inline void OperationProcedure::toRightTracker(OperationTask* task) noexcept
{
    // Move the task to the bucket matching its current state.
    switch (task->state()) {
    case OperationTask::State::WaitingForStart:
        trackAsActiveTask(task);
        break;
    case OperationTask::State::Aborted:
    case OperationTask::State::Timeout:
    case OperationTask::State::Failed:
        trackAsFailedTask(task);
        break;
    case OperationTask::State::Blocked:
    case OperationTask::State::BlockedFromDependencies:
        trackAsBlockedTask(task);
        break;
    case OperationTask::State::Suspended:
        trackAsSuspendedTask(task);
        break;
    default:
        Q_ASSERT(OperationTask::State::Succeeded == task->state());
        // Make sure the task is no longer in the active bucket
        m_activeTask.remove(asHashKey(task));
        break;
    }
}

inline void OperationProcedure::onStatusChangedForUncompletedWatching() noexcept
{
    // If this slot fires, we are monitoring one of the previously failed tasks.
    auto* task = qobject_cast<OperationTask*>(sender());
    Q_ASSERT(task != nullptr);
    constexpr auto TaskMapV = uncompletedTaskMapFn();
    for (auto& getTaskMapFn : TaskMapV) {
        TaskHash& map = std::invoke(getTaskMapFn, this);
        if (map.remove(asHashKey(task))) {
            break;
        }
    }
    // Defensive check: the task must have been removed and not exist elsewhere.
    Q_ASSERT(std::all_of(TaskMapV.cbegin(), TaskMapV.cend(),
                          [=](auto getMapFn) -> bool {
                              TaskHash& map = (this->*getMapFn)();
                              return !map.contains(asHashKey(task));
                          }));

    // Disable the watch connection; it will be re-armed by the matching trackAs* call.
    constexpr bool Enable = false;
    enableOnStatusChangeForUncompletedWatching<Enable>(task);

    toRightTracker(task);
    onTaskEnded(task);
}

inline OperationTask* OperationProcedure::onTaskEnded(QObject* taskAsObj) noexcept
{
    auto* taskPtr = qobject_cast<OperationTask*>(taskAsObj);
    Q_ASSERT(taskPtr != nullptr);

    disconnectTo(taskPtr);   // drop any active end-of-task connections
    toRightTracker(taskPtr); // move into the proper bucket

    if (taskPtr->hasNext()) {
        if (!taskPtr->canProcessNextTask() // we cannot proceed
            && taskPtr->isBlocked()        // because this task is blocked
            && m_activeTask.isEmpty()      // and no other task is active
            && m_suspendedTask.isEmpty())  // and none is suspended
        {
            emit procedureCompleted();     // the chain is permanently halted
        } else {
            for (auto* nextTask : taskPtr->nextTask().value()) {
                Q_ASSERT_X(nextTask->isSuspended() == m_suspendedTask.contains(asHashKey(nextTask)),
                           Q_FUNC_INFO, "Wrong tracking for suspended task");
                if (nextTask->isIdle()) {
                    connectTo(nextTask);
                    nextTask->start();
                } else if (nextTask->isBlockedForDependencies()) {
                    // Connection is already in place via enableOnStatusChangeForUncompletedWatching
                    // (set up by trackAsUncompledTask).
                    nextTask->start();
                }
            }
        }
    } else {
        // Reached a "leaf" of the procedure graph: are all end-front tasks processed?
        if (std::ranges::all_of(m_endTask, &OperationTask::wasProcessed)) {
            Q_ASSERT(!hasActiveTask() && !hasSuspendedTask());
            emit procedureCompleted();
        }
    }
    return taskPtr;
}

template <bool Force>
inline void OperationProcedure::setState(State val) noexcept
{
    if constexpr (!Force) {
        // Do not overwrite "incomplete" states from a regular transition.
        if (m_state == State::PartialBlocked || m_state == State::Suspended
            || m_state == State::Failed) {
            return;
        }
    }
    QtSupportHelperNs::set_value(val, m_state, &OperationProcedure::stateChanged, this);
}

template <bool Enable>
inline void OperationProcedure::enableOnStatusChangeForUncompletedWatching(OperationTask* task) noexcept
{
    QtSupportHelperNs::toggleConnection<Enable, &OperationTask::stateChanged,
                                         &OperationProcedure::onStatusChangedForUncompletedWatching>
        (task, this, Qt::UniqueConnection);
}

template <auto HashTaskRefFn, auto ConnectionTaskFn>
inline void OperationProcedure::trackTask(OperationTask* task) noexcept
{
    static_assert(std::is_invocable_r_v<TaskHash&, decltype(HashTaskRefFn), OperationProcedure>,
                  "HashTaskRefFn must return a TaskHash& given an OperationProcedure");
    static_assert(std::is_invocable_v<decltype(ConnectionTaskFn), OperationProcedure, OperationTask*>,
                  "ConnectionTaskFn must accept (OperationProcedure*, OperationTask*)");

    TaskHash& taskHash = std::invoke(HashTaskRefFn, this);
    if (taskHash.contains(asHashKey(task))) {
#ifndef NDEBUG
        fprintf(stderr, "Re-adding existing task %s in procedure %s.\n",
                task->idStr().toLocal8Bit().constData(),
                m_name.toLocal8Bit().constData());
#endif
        return;
    }
    std::invoke(ConnectionTaskFn, this, task);
    taskHash.insert(asHashKey(task), task);
}

template <auto HashTaskRefFn>
inline void OperationProcedure::trackAsUncompledTask(OperationTask* task) noexcept
{
    constexpr bool EnableCon = true;
    constexpr auto ConnectFn = &OperationProcedure::enableOnStatusChangeForUncompletedWatching<EnableCon>;
    trackTask<HashTaskRefFn, ConnectFn>(task);
}
