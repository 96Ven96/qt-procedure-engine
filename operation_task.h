#pragma once

#include <optional>
#include <ranges>
#include <set>
#include <unordered_set>
#include <functional>

#include <QObject>
#include <QTimer>
#include <QHash>
#include <QList>
#include <QString>
#include <QScopedPointer>

#include <template_defines.h>

#ifdef QT_DEBUG
#  include <QDebug>
#endif

class OperationTask; // forward declaration for OperationTaskNs::Private

/**
 * @brief Compile-time concepts and helpers that constrain the binding-logic API
 *        of OperationTask.
 *
 * Each sub-namespace has a focused role:
 *  - Private:        internal trait detection.
 *  - BinderConcept:  validity checks for (Signal, Object, Validator) triplets.
 *  - Helper:         BindingLogic struct, bundles a signal + object + validator.
 *  - Traits:         concept-checks for BindingLogic tuples.
 *  - Utils:          public utility views over task containers.
 */
namespace OperationTaskNs {

    namespace Private {

        /// @brief True if T is a container whose value_type is OperationTask (or pointer to it).
        template <typename T>
        concept IsTaskContainer = requires {
            typename T::value_type;
        } && std::is_same_v<std::remove_cvref_t<std::remove_pointer_t<typename T::value_type>>,
                            OperationTask>;

    } // namespace Private

    namespace BinderConcept {

        /// @brief True if Validator is the disabled marker (nullptr).
        template <typename Validator>
        concept IsNullValidator = std::is_same_v<std::remove_cvref_t<Validator>, std::nullptr_t>;

        /// @brief True if Validator can be wired through Signal — same argument list.
        template <typename Signal, typename Validator>
        concept IsConnectableValidator = !IsNullValidator<Validator>
            && FunctionTraitsNs::are_connectable_for_input_v<Signal, Validator>;

        /// @brief Validator is one of: null, nullary returning bool, or signal-compatible.
        template <typename Signal, typename Validator>
        concept IsValidValidator = IsNullValidator<Validator>
            || std::is_invocable_r_v<bool, Validator>
            || IsConnectableValidator<Signal, Validator>;

        /// @brief Cannot connect Qt signals on const objects.
        template <typename Obj>
        concept IsValidObjType = !std::is_const_v<std::remove_pointer_t<Obj>>;

        /// @brief Triplet check: Signal is a Qt signal of Obj, Validator is valid, Obj is non-const.
        template <typename Obj, typename Signal, typename Validator>
        concept ValidLogicBinder = QtConceptNs_::QtSignalLike<Signal, std::remove_pointer_t<Obj>>
            && IsValidValidator<Signal, Validator>
            && IsValidObjType<Obj>;

    } // namespace BinderConcept

    namespace Helper {

        /**
         * @brief Bundles a signal pointer, an object, and an optional validator
         *        into a typed value usable inside a tuple of bindings.
         *
         * The two constructors cover the "no validator" path (Validator = nullptr_t)
         * and the general path.
         */
        template <auto Signal_, typename Obj, typename ValidateOperation>
            requires OperationTaskNs::BinderConcept::ValidLogicBinder<Obj, decltype(Signal_), ValidateOperation>
        struct BindingLogic {
            static constexpr auto Signal = Signal_;
            using ObjectType    = Obj;
            using ValidatorType = ValidateOperation;
            Obj *object;
            ValidateOperation validator;

            explicit BindingLogic(Obj *object_, ValidateOperation validator_)
                : object{std::move(object_)}, validator{std::move(validator_)} {}

            template <typename V = ValidateOperation>
                requires BinderConcept::IsNullValidator<ValidateOperation>
            explicit BindingLogic(Obj *object_)
                : object{object_}, validator{nullptr} {}
        };

    } // namespace Helper

    namespace Traits {

        /// @brief Compile-time check that BindStrT exposes the BindingLogic surface.
        template <typename BindStrT>
        concept IsBindingLogic = requires(BindStrT bindStrT) {
            // Signal must exist as a static constexpr member
            { BindStrT::Signal };

            // Required type aliases
            typename BindStrT::ObjectType;
            typename BindStrT::ValidatorType;

            // Required members
            { bindStrT.object }    -> std::convertible_to<typename BindStrT::ObjectType*>;
            { bindStrT.validator } -> std::same_as<typename BindStrT::ValidatorType&>;

            // Required constructor
            requires std::is_constructible_v<BindStrT, typename BindStrT::ObjectType*,
                                              typename BindStrT::ValidatorType&&>;
        };

        template <typename... BindStrT>
        concept IsBindingLogics = (IsBindingLogic<BindStrT> && ...);

        /// @brief True if BindStrTuple is a tuple-like of BindingLogic types.
        template <typename BindStrTuple>
        concept IsBindingLogicTuple = requires(BindStrTuple bindStrTuple) {
            // Must be tuple-like
            typename std::tuple_size<BindStrTuple>::type;
        } && []<std::size_t... Is>(std::index_sequence<Is...>) {
            return (IsBindingLogic<std::tuple_element_t<Is, BindStrTuple>> && ...);
        }(std::make_index_sequence<std::tuple_size_v<BindStrTuple>>{});

    } // namespace Traits

    namespace Utils {

        /**
         * @brief Returns a lazy view over @p container yielding only the tasks
         *        for which the member-function TaskFn returns true.
         *
         * @code
         *   auto suspended = filterTasks<&OperationTask::isSuspended>(container);
         *   for (auto* t : suspended) { ... }
         * @endcode
         */
        template <auto TaskFn, typename TaskContainer>
            requires (Private::IsTaskContainer<TaskContainer>
                      && std::is_invocable_r_v<bool, decltype(TaskFn), typename TaskContainer::value_type>)
        [[nodiscard]] inline auto filterTasks(TaskContainer& container) noexcept {
            return container | std::views::filter([](auto& task) -> bool {
                return std::invoke(TaskFn, task);
            });
        }

    } // namespace Utils

} // namespace OperationTaskNs


/**
 * @brief A single node in an OperationProcedure graph.
 *
 * Each OperationTask owns a small state machine that represents one unit of
 * work inside a larger procedure. It tracks the lifecycle of that work
 * (idle / waiting / running / succeeded / failed / blocked / suspended /
 * aborted / timed-out) and supports:
 *  - an optional timeout,
 *  - an optional start delay,
 *  - "blocking" semantics — a blocking task that fails halts the whole chain,
 *  - "wait after completed" semantics — pause the chain until externally resumed,
 *  - dependencies on other tasks, with cycle detection,
 *  - configurable success/failure bindings to external Qt signals, with an
 *    optional validator callable.
 *
 * Tasks are typically owned by an OperationProcedure through Qt parent
 * ownership and should not be manually deleted while a procedure is alive.
 */
class OperationTask : public QObject
{
    Q_OBJECT

public:

    /// @brief Return value of a StartLogic callable.
    ///
    /// - nullopt        → no async work needed; the task is considered started
    ///                    and verification proceeds immediately.
    /// - some(true)     → start succeeded; the task transitions to Running.
    /// - some(false)    → start failed; the task transitions to Failed.
    using StartLogicReturnT = std::optional<bool>;
    using StartLogic        = std::function<StartLogicReturnT()>;
    using TaskList          = QList<OperationTask*>;
    using OptionalTaskList  = std::optional<TaskList>;
    using IdT               = qint32;
    using TypeT             = qint16;
    using IdToStringT       = std::function<QString(const IdT&)>;
    using TypeToStringT     = std::function<QString(const TypeT&)>;

    /// @brief Sentinel passed as "no validator" placeholder in binding helpers.
    static constexpr std::nullptr_t NoValidator = nullptr;

    /// @brief Customisable global stringifier for IdT (defaults to decimal QString).
    static inline IdToStringT g_idToStringLambda =
        [](const IdT& val) noexcept -> QString { return QString::number(val); };

    /// @brief Customisable global stringifier for TypeT (defaults to decimal QString).
    static inline TypeToStringT g_typeToStringLambda =
        [](const TypeT& val) noexcept -> QString { return QString::number(val); };

    [[nodiscard]] static QString idToString(const IdT& val) noexcept   { return g_idToStringLambda(val); }
    [[nodiscard]] static QString typeToString(const TypeT& val) noexcept { return g_typeToStringLambda(val); }

    /**
     * @brief Cycle-detecting depth-first check: does @p task transitively
     *        depend on @p taskToTest?
     *
     * @p visited is mutated to keep track of already-explored nodes.
     */
    [[nodiscard]] static bool dependFrom(const OperationTask& task,
                                          const OperationTask& taskToTest,
                                          std::unordered_set<const OperationTask*>& visited) noexcept;

    /// @brief Convenience overload — creates a local visited set.
    [[nodiscard]] static bool dependFrom(const OperationTask& task,
                                          const OperationTask& taskToTest) noexcept {
        std::unordered_set<const OperationTask*> visitedSet;
        return dependFrom(task, taskToTest, visitedSet);
    }

    /// @brief Lifecycle states of an OperationTask.
    enum class State {
        Idle,                    /*!< Never started. */
        WaitingForStart,         /*!< Pre-start phase caused by a non-zero start delay. */
        Running,                 /*!< Currently executing. */
        Succeeded,               /*!< Finished successfully. */
        Failed,                  /*!< Finished with failure. */
        Blocked,                 /*!< Failed AND blocking — halts the whole chain. */
        Suspended,               /*!< Suspended (manual hold, or waiting for external resume). */
        Aborted,                 /*!< Aborted by an explicit abort() call. */
        BlockedFromDependencies, /*!< Cannot run because a blocking dependency is itself blocked. */
        Timeout                  /*!< The configured timeout has fired. */
    };

    explicit OperationTask(QObject* parent = nullptr) : QObject{parent} { defineSelfConnections(); }

    // -------------------------------------------------------------------------
    // Parameters — getters
    // -------------------------------------------------------------------------

    [[nodiscard]] IdT id() const noexcept     { return m_id; }
    [[nodiscard]] QString idStr() const noexcept   { return idToString(m_id); }
    [[nodiscard]] TypeT type() const noexcept { return m_type; }
    [[nodiscard]] QString typeStr() const noexcept { return typeToString(m_type); }
    [[nodiscard]] const OptionalTaskList& nextTaskC() const noexcept { return m_nextSteps; }
    [[nodiscard]] OptionalTaskList& nextTask() noexcept              { return m_nextSteps; }
    [[nodiscard]] std::optional<int> timeoutMs() const noexcept {
        return m_timeoutTimer.isNull() ? std::optional<int>{} : m_timeoutTimer->interval();
    }
    [[nodiscard]] std::optional<quint16> startDelayMs() const noexcept { return m_startDelayMs; }
    [[nodiscard]] State state() const noexcept                          { return m_state; }
    [[nodiscard]] bool isBlocking() const noexcept                      { return m_isBlocking; }
    [[nodiscard]] bool waitAfterCompleted() const noexcept              { return m_waitAfterCompleted; }
    [[nodiscard]] const OptionalTaskList& dependenciesC() const noexcept     { return m_taskDependencies; }
    [[nodiscard]] OptionalTaskList& dependencies() noexcept                  { return m_taskDependencies; }
    [[nodiscard]] const OptionalTaskList& onTaskFailedTaskListC() const noexcept { return m_onTaskFailed; }
    [[nodiscard]] OptionalTaskList& onTaskFailedTaskList() noexcept              { return m_onTaskFailed; }

    // -- shortcut state queries
    [[nodiscard]] bool wasProcessed() const noexcept       { return !isIdle() && !isRunning() && !isWaitingForStart() && !isSuspended(); }
    [[nodiscard]] bool isIdle() const noexcept             { return m_state == State::Idle; }
    [[nodiscard]] bool isRunning() const noexcept          { return m_state == State::Running; }
    [[nodiscard]] bool isBlocked() const noexcept          { return m_state == State::Blocked; }
    [[nodiscard]] bool isBlockedForDependencies() const noexcept { return m_state == State::BlockedFromDependencies; }
    [[nodiscard]] bool isWaitingForStart() const noexcept  { return m_state == State::WaitingForStart; }
    [[nodiscard]] bool isSuspended() const noexcept        { return m_state == State::Suspended; }
    [[nodiscard]] bool hasNext() const noexcept            { return m_nextSteps.has_value(); }
    [[nodiscard]] bool hasSucceed() const noexcept         { return m_state == State::Succeeded; }
    [[nodiscard]] bool hasFailed() const noexcept {
        switch (m_state) {
        case State::Failed:
        case State::Aborted:
        case State::Timeout: return true;
        default:             return false;
        }
    }
    [[nodiscard]] bool hasFinished() const noexcept        { return hasSucceed() || hasFailed(); }
    [[nodiscard]] bool canProcessNextTask() const noexcept { return (hasSucceed() || !isBlocking()) && !waitAfterCompleted(); }
    [[nodiscard]] bool canStartTask() const noexcept;
    [[nodiscard]] bool hasDependencies() const noexcept    { return m_taskDependencies.has_value(); }
    [[nodiscard]] bool onTaskEndedProcessTaskEnabled() const noexcept { return m_onTaskFailed.has_value(); }
    [[nodiscard]] bool canRepeatTask() const noexcept      { return wasProcessed() && !isBlockedForDependencies(); }

    // -------------------------------------------------------------------------
    // Parameters — setters
    // -------------------------------------------------------------------------

    void setId(IdT val) noexcept                    { m_id = val; }
    void setType(TypeT val) noexcept                { m_type = val; }
    void disableTimeout() noexcept                  { m_timeoutTimer.reset(); }
    bool setTimeoutMs(std::optional<quint16> val) noexcept;
    void setStartDelayMs(std::optional<quint16> val) noexcept { m_startDelayMs = val; }
    void setNextStep(const TaskList& val) noexcept  { setOptionalTaskList<&OperationTask::nextTask>(val); }
    void setIsBlocking(bool val) noexcept           { Q_ASSERT(isIdle()); m_isBlocking = val; }
    void setWaitAfterCompleted(bool val) noexcept   { Q_ASSERT(isIdle()); m_waitAfterCompleted = val; }
    void resetState() noexcept                      { setState(State::Idle); }

    // -------------------------------------------------------------------------
    // Logic configuration
    // -------------------------------------------------------------------------

    void setStartLogic(const StartLogic& logic) noexcept { m_startLogic = logic; }

    // - Single-binding configuration
    template <auto ObjSignal, typename Obj, typename ValidateOperation>
    void setBindSucceedLogic(Obj obj, ValidateOperation validator) noexcept
    { appendBindLogic<BinderType::Succeed, &OperationTask::taskCompletedAndVerificationNeeded, ObjSignal>(obj, validator); }

    template <auto ObjSignal, typename Obj, typename ValidateOperation>
    void setBindFailedLogic(Obj obj, ValidateOperation validator) noexcept
    { appendBindLogic<BinderType::Failed, &OperationTask::taskFailed, ObjSignal>(obj, validator); }

    // - Tuple-based configuration (multiple bindings at once)
    template <typename BindingLogicTupleT>
    void setBindSucceedLogicFromTuple(BindingLogicTupleT val) noexcept
    { appendBindLogics<BinderType::Succeed, &OperationTask::taskCompletedAndVerificationNeeded>(val); }

    template <typename BindingLogicTupleT>
    void setBindFailedLogicFromTuple(BindingLogicTupleT val) noexcept
    { appendBindLogics<BinderType::Failed, &OperationTask::taskFailed>(val); }

    // - Reset binding logic
    bool resetSucceedLogic() noexcept { return resetBindLogic<BinderType::Succeed>(); }
    bool resetFailedLogic() noexcept  { return resetBindLogic<BinderType::Failed>(); }
    bool resetBindLogics() noexcept   { return resetSucceedLogic() && resetFailedLogic(); }

    // - "On task failed" task chain
    void setOnTaskFailedLogic(const TaskList& list) noexcept { setOptionalTaskList<&OperationTask::onTaskFailedTaskList>(list); }
    void resetOnTaskFailedLogic() noexcept                   { setOptionalTaskList<&OperationTask::onTaskFailedTaskList>(std::nullopt); }

    // - Dependencies
    void setDependencies(const TaskList& list) noexcept;
    void resetDependencies() noexcept                        { setOptionalTaskList<&OperationTask::dependencies>(std::nullopt); }

    // -------------------------------------------------------------------------
    // Operations
    // -------------------------------------------------------------------------

    /// @brief Attempt to start the task. @tparam Force skips canStartTask() check.
    template <bool Force = false> bool start() noexcept;

    /// @brief Force the task into the Aborted state.
    void abort() noexcept { setState(State::Aborted); }

    /// @brief Resume from Suspended; @tparam TaskHasSucceed selects the verification path.
    template <bool TaskHasSucceed = true> void goOn() noexcept;

    /// @brief Re-run a processed task. Returns true if the start succeeded.
    bool repeat() noexcept;

    /// @brief Resume from Suspended back to Idle and start again.
    bool resume() noexcept;

    /// @brief Force the task into the Suspended state.
    void suspend() noexcept { setState(State::Suspended); }

signals:

    void stateChanged();

    void taskAboutToStart();
    void taskStarted();

    void taskFailed();
    void taskTimeout();
    void taskCompletedAndVerificationNeeded(); ///< Internal: emitted before final success verification.
    void taskSucceed();

    void chainBlocked();

private:

    enum class BinderType { Succeed, Failed };

    using LogicBinder     = std::function<QMetaObject::Connection(void)>;
    using LogicBinderList = QList<LogicBinder>;
    using ConnectionList  = QList<QMetaObject::Connection>;

    // -------------------------------------------------------------------------
    // Optional-list setter — accepts TaskList, std::optional<TaskList>, or std::nullopt
    // -------------------------------------------------------------------------

    template <auto VariablePtr, typename T>
        requires (std::is_invocable_r_v<OptionalTaskList&, decltype(VariablePtr), OperationTask>
                  && (// optional<TaskList> input
                      (FunctionTraitsNs::is_std_optional_v<std::decay_t<T>>
                       && std::is_same_v<FunctionTraitsNs::optional_value_t<std::decay_t<T>>, TaskList>)
                      // reset via nullopt
                      || std::is_same_v<std::decay_t<T>, std::nullopt_t>
                      // direct list
                      || std::is_same_v<std::decay_t<T>, TaskList>))
    void setOptionalTaskList(T val) noexcept {
        Q_ASSERT(isIdle());
        OptionalTaskList& list = std::invoke(VariablePtr, this);
        if constexpr (FunctionTraitsNs::is_std_optional_v<T>) {
            // Unwrap the optional and dispatch to the appropriate branch
            // so that empty-list normalisation and nullopt handling stay
            // in a single place.
            if (val.has_value()) setOptionalTaskList<VariablePtr>(*val);
            else                  setOptionalTaskList<VariablePtr>(std::nullopt);
        } else if constexpr (std::is_same_v<std::nullopt_t, T>) {
            list = std::nullopt;
        } else { // T == TaskList
            if (val.isEmpty()) {
                setOptionalTaskList<VariablePtr>(std::nullopt);
            } else {
                list = std::optional{val};
            }
        }
    }

    void enableConnectionToProcessOnFailedTaskStack(bool enable) noexcept;
    void defineSelfConnections() noexcept;

    // -------------------------------------------------------------------------
    // Binding-logic plumbing (variadic dispatch from a tuple, then per-element append)
    // -------------------------------------------------------------------------

    template <BinderType Type, auto OpTaskSignal, typename BindingLogicTupleT>
        requires OperationTaskNs::Traits::IsBindingLogicTuple<BindingLogicTupleT>
    void appendBindLogics(const BindingLogicTupleT& tuple) noexcept {
        std::apply([this](auto&&... logics) -> void {
            (appendBindLogic<Type, OpTaskSignal, std::remove_cvref_t<decltype(logics)>::Signal>
             (logics.object, logics.validator), ...);
        }, tuple);
    }

    template <BinderType Type, auto OpTaskSignal, auto ObjSignal,
              typename Obj, typename ValidateOperation>
        requires (OperationTaskNs::BinderConcept::ValidLogicBinder<Obj, decltype(ObjSignal), ValidateOperation>
                  && QtConceptNs_::QtSignalLike<decltype(OpTaskSignal), OperationTask>)
    void appendBindLogic(Obj obj, ValidateOperation validator) noexcept {
        auto* objPtr = ConversionTypesNs::objectPtr(obj);
        LogicBinder binder = [this, objPtr, validator] () -> QMetaObject::Connection {
            if constexpr (OperationTaskNs::BinderConcept::IsNullValidator<ValidateOperation>) {
                // No validator: connect signal directly to the OpTaskSignal
                return connect(objPtr, ObjSignal, this, OpTaskSignal);
            } else if constexpr (OperationTaskNs::BinderConcept::IsConnectableValidator<decltype(ObjSignal),
                                                                                       ValidateOperation>) {
                // Validator wired through Signal: forward the args, gate the emit
                auto lambda = [this, validator = std::move(validator)](auto&&... args) {
                    if (validator(std::forward<decltype(args)>(args)...)) {
                        emit (this->*OpTaskSignal)();
                    }
                };
                return connect(objPtr, ObjSignal, this, std::move(lambda));
            } else {
                // Nullary validator: gate the emit on its result
                return connect(objPtr, ObjSignal, this, [this, validator] () {
                    if (validator()) { emit (this->*OpTaskSignal)(); }
                });
            }
        };
        if constexpr (Type == BinderType::Succeed) {
            m_succeedBinder.append(binder);
        } else if constexpr (Type == BinderType::Failed) {
            m_failedBinder.append(binder);
        } else {
            // Template-parameter-dependent assertion: only fires when an
            // unhandled enumerator is added to BinderType.
            static_assert(Type == BinderType::Succeed || Type == BinderType::Failed,
                          "Added a new BinderType value but it is not managed.");
        }
    }

    void setState(State val) noexcept {
        QtSupportHelperNs::set_value(val, m_state, &OperationTask::stateChanged, this);
    }

    template <BinderType Type> bool resetBindLogic() noexcept;

    // - Runtime connection toggles
    void disableRuntimeConnection() noexcept { enableRuntimeConnection<false>(); }
    void activateRuntimeConnection() noexcept { enableRuntimeConnection<true>(); }
    template <bool Enable> void enableRuntimeConnection() noexcept;
    template <bool Enable, auto BinderVar, auto TargetContainer>
    void enableRuntimeConnectionWithTarget() noexcept;

    // - Internal start / chain progression
    bool startProcedurePrivate() noexcept;
    void processNextLayer() noexcept;

    // -------------------------------------------------------------------------
    // Internal slots
    // -------------------------------------------------------------------------

    void onStateChanged() noexcept;
    template <State NewState> void setStateAndEnded() noexcept {
        setState(NewState);
        onTaskEnded<NewState != State::Succeeded>();
    }
    void onTaskTimeout() noexcept { setStateAndEnded<State::Timeout>(); }
    void onTaskSucceed() noexcept { setStateAndEnded<State::Succeeded>(); }
    template <bool ProcessOnFailed = false> void onTaskFailed() noexcept;
    template <bool HasFailed> void onTaskEnded() noexcept;
    void onTaskCompletedAndVerificationNeeded() noexcept;

    // -------------------------------------------------------------------------
    // Instance variables
    // -------------------------------------------------------------------------

    IdT  m_id  = 0;
    TypeT m_type = 0;
    OptionalTaskList m_nextSteps;
    OptionalTaskList m_onTaskFailed;
    QScopedPointer<QTimer> m_timeoutTimer; /*!< Timeout timer for this task. */
    std::optional<quint16> m_startDelayMs; /*!< Delay (ms) between the start command and the actual start. */
    bool m_isBlocking = true;              /*!< A blocking task that fails or aborts halts the whole chain. */
    bool m_waitAfterCompleted = false;     /*!< If true, the transition to the next layer is driven externally. */
    bool m_forceGoOnFromExternal = false;
    OptionalTaskList m_taskDependencies;   /*!< Dependencies — the task cannot start until all of them are processed. */

    StartLogic m_startLogic = [this]() -> std::optional<bool> {
#ifdef QT_DEBUG
        qDebug() << "Using default starting logic for task: " << m_id;
#endif
        return std::nullopt;
    };
    LogicBinderList m_succeedBinder;
    LogicBinderList m_failedBinder;

    ConnectionList m_succedConnections;
    ConnectionList m_failedConnections;

    // Runtime
    State m_state = State::Idle;

};

// -----------------------------------------------------------------------------
// Inline definitions
// -----------------------------------------------------------------------------

inline bool OperationTask::setTimeoutMs(std::optional<quint16> val) noexcept
{
    if (!val.has_value()) {
        if (!m_timeoutTimer.isNull() && m_timeoutTimer->isActive()) {
            return false;
        }
        m_timeoutTimer.reset();
        return true;
    }

    if (m_timeoutTimer.isNull()) {
        m_timeoutTimer.reset(new QTimer);
        m_timeoutTimer->setSingleShot(true);
        connect(m_timeoutTimer.data(), &QTimer::timeout, this, &OperationTask::taskTimeout);
    }
    if (m_timeoutTimer->isActive()) {
        return false;
    }
    m_timeoutTimer->setInterval(val.value());
    return true;
}

inline void OperationTask::setDependencies(const TaskList& list) noexcept
{
    Q_ASSERT_X(list.isEmpty() || std::all_of(list.cbegin(), list.cend(),
                                              [this](const OperationTask* task) -> bool {
                                                  return !dependFrom(*this, *task);
                                              }),
               Q_FUNC_INFO, "Circular dependencies detected");
    setOptionalTaskList<&OperationTask::dependencies>(list);
}

template <bool TaskHasSucceed>
inline void OperationTask::goOn() noexcept
{
    Q_ASSERT_X(isSuspended(), Q_FUNC_INFO, "Resume from non-suspended task");
    if constexpr (TaskHasSucceed) {
        emit taskSucceed();
    } else {
        qWarning() << "Forcing to go on without validating the task";
        // HasFailed == false: success path, but skipping verification.
        onTaskEnded<false>();
    }
}

/*!
 * @brief Re-run the task.
 * @return true if the (re)start succeeded, false otherwise.
 */
inline bool OperationTask::repeat() noexcept
{
    Q_ASSERT_X(canRepeatTask(), Q_FUNC_INFO, "Task should not be repeated");
    setState(State::Idle);
    return start();
}

inline bool OperationTask::resume() noexcept
{
    Q_ASSERT_X(isSuspended(), Q_FUNC_INFO, "Resume from non-suspended task");
    setState(State::Idle);
    return start();
}

inline void OperationTask::enableConnectionToProcessOnFailedTaskStack(bool enable) noexcept
{
    QtSupportHelperNs::toggleConnection(!enable, this, &OperationTask::taskFailed, this,
                                        &OperationTask::onTaskFailed<false>, Qt::UniqueConnection);
    QtSupportHelperNs::toggleConnection(enable, this, &OperationTask::taskFailed, this,
                                        &OperationTask::onTaskFailed<true>, Qt::UniqueConnection);
}

template <bool Force>
inline bool OperationTask::start() noexcept
{
    if constexpr (!Force) {
        if (!canStartTask()) {
            if (isBlockedForDependencies()) {
                const TaskList& dependencies = m_taskDependencies.value();
                if (std::ranges::any_of(dependencies, [](const OperationTask* task) -> bool {
                        return task->isBlocking() && task->isBlocked();
                    })) {
                    // No dependency will ever unblock this task.
                    setState(State::BlockedFromDependencies);
                }
            }
            return false;
        }
    }
    setState(State::WaitingForStart);
    emit taskAboutToStart();
    if (!m_startDelayMs.has_value()) {
        return startProcedurePrivate();
    }
    QTimer::singleShot(m_startDelayMs.value(), this, &OperationTask::startProcedurePrivate);
    return true;
}

inline bool OperationTask::dependFrom(const OperationTask& task,
                                       const OperationTask& taskToTest,
                                       std::unordered_set<const OperationTask*>& visited) noexcept
{
    if (!task.hasDependencies()) {
        return false;
    }

    for (const auto* depTask : std::as_const(task.dependenciesC().value())) {
        if (visited.contains(depTask)) {
            continue; // already explored
        }
        visited.insert(depTask);
        if (depTask == &taskToTest) {
            return true;
        }
        if (depTask->id() == task.id()) {
            Q_ASSERT(false);
            fprintf(stderr, "Redefinition of task id\n");
        }
        if (dependFrom(*depTask, taskToTest, visited)) {
            return true;
        }
    }
    return false;
}

inline bool OperationTask::canStartTask() const noexcept
{
    // Must be either idle or blocked-by-dependencies (so the chain can retry).
    if (!(isIdle() || isBlockedForDependencies())) {
        return false;
    }
    if (hasDependencies()) {
        const TaskList& dependencies = m_taskDependencies.value();
        Q_ASSERT(!dependencies.isEmpty());
        return std::ranges::all_of(dependencies, [](const OperationTask* task) -> bool {
            return task->canProcessNextTask();
        });
    }
    return true;
}

inline void OperationTask::defineSelfConnections() noexcept
{
    connect(this, &OperationTask::taskTimeout, this, &OperationTask::onTaskTimeout);
    connect(this, &OperationTask::taskCompletedAndVerificationNeeded,
            this, &OperationTask::onTaskCompletedAndVerificationNeeded);
    connect(this, &OperationTask::taskSucceed, this, &OperationTask::onTaskSucceed);
    enableConnectionToProcessOnFailedTaskStack(false);
    connect(this, &OperationTask::stateChanged, this, &OperationTask::onStateChanged);
}

inline bool OperationTask::startProcedurePrivate() noexcept
{
    emit taskStarted();
    auto startRet = m_startLogic();
    if (!startRet.has_value()) {
        // The start logic decided no async work is needed — proceed to verification.
        emit taskCompletedAndVerificationNeeded();
        return true;
    }
    activateRuntimeConnection();
    if (!startRet.value()) {
        // The start logic itself failed.
        emit taskFailed();
        return false;
    }
    if (!m_timeoutTimer.isNull()) {
        m_timeoutTimer->start();
    }
    setState(State::Running);
    return true;
}

inline void OperationTask::processNextLayer() noexcept
{
    if (!m_nextSteps.has_value()) {
        return;
    }
    for (auto* nextTask : m_nextSteps.value()) {
        nextTask->start();
    }
}

inline void OperationTask::onStateChanged() noexcept
{
    switch (m_state) {
    case State::Aborted:
    case State::Blocked:
    case State::BlockedFromDependencies:
    case State::Failed:
    case State::Idle:
    case State::Succeeded:
    case State::Suspended:
    case State::Timeout:         disableRuntimeConnection(); return;
    case State::WaitingForStart:
    case State::Running:         break;
    default:
        Q_ASSERT_X(false, Q_FUNC_INFO, "Unconsidered state path");
        break;
    }
}

template <bool HasFailed>
inline void OperationTask::onTaskEnded() noexcept
{
    if constexpr (HasFailed) {
        Q_ASSERT_X(m_state != State::Succeeded, Q_FUNC_INFO, "Calling wrong function");
        if (m_isBlocking) {
            // The task ended in a failure-like state and is blocking — halt the chain.
            setState(State::Blocked);
            emit chainBlocked();
            return;
        }
    }
    processNextLayer();
}

inline void OperationTask::onTaskCompletedAndVerificationNeeded() noexcept
{
    if (m_waitAfterCompleted) {
        setState(State::Suspended);
        emit chainBlocked();
        return;
    }
    emit taskSucceed();
}

template <bool Enable>
inline void OperationTask::enableRuntimeConnection() noexcept
{
    enableRuntimeConnectionWithTarget<Enable,
                                       &OperationTask::m_succeedBinder,
                                       &OperationTask::m_succedConnections>();
    enableRuntimeConnectionWithTarget<Enable,
                                       &OperationTask::m_failedBinder,
                                       &OperationTask::m_failedConnections>();
}

template <bool Enable, auto BinderVar, auto TargetContainer>
inline void OperationTask::enableRuntimeConnectionWithTarget() noexcept
{
    static_assert(std::is_member_object_pointer_v<decltype(BinderVar)>,
                  "BinderVar must be a member object pointer");
    static_assert(std::is_member_object_pointer_v<decltype(TargetContainer)>,
                  "TargetContainer must be a member object pointer");

    ConnectionList& targetConnCont = this->*TargetContainer;
    if constexpr (Enable) {
        if (!targetConnCont.isEmpty()) {
            Q_ASSERT_X(false, Q_FUNC_INFO, "Append definition");
            return;
        }
        const LogicBinderList& binderRef = this->*BinderVar;
        for (const LogicBinder& bind : binderRef) {
            targetConnCont.append(bind());
        }
    } else {
        for (QMetaObject::Connection conn : targetConnCont) {
            disconnect(conn);
        }
        targetConnCont.clear();
    }
}

template <OperationTask::BinderType Type>
inline bool OperationTask::resetBindLogic() noexcept
{
    if (!isIdle()) {
        return false;
    }
    // Sanity check for disconnect-logic consistency.
    Q_ASSERT(m_succedConnections.isEmpty() && m_failedConnections.isEmpty());
    if constexpr (Type == BinderType::Succeed) {
        m_succeedBinder.clear();
    } else {
        m_failedBinder.clear();
    }
    return true;
}

template <bool ProcessOnFailed>
inline void OperationTask::onTaskFailed() noexcept
{
    setStateAndEnded<State::Failed>();
    if constexpr (ProcessOnFailed) {
        Q_ASSERT_X(onTaskEndedProcessTaskEnabled(), Q_FUNC_INFO,
                   "on-task-failed chain enabled but no tasks were registered");
        for (auto* nextTask : m_onTaskFailed.value()) {
            nextTask->start();
        }
    }
}
