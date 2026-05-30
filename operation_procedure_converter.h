#pragma once

// std
#include <string_view>

// Qt
#include <QJsonObject>
#include <QJsonArray>

// ITP
#include "template_defines.h"
#include "operation_task_factory.h"
#include "operation_procedure_factory.h"

namespace OperationConverterNs {
    namespace Json {
        namespace Name {
            namespace Common {
                constexpr const auto Name = std::to_array("name");
                constexpr const auto Description = std::to_array("description");
            } // namespace Common
            namespace Task {
                constexpr const auto Id = std::to_array("id");
                constexpr const auto OpType = std::to_array("type");
                constexpr const auto NextTaskList = std::to_array("next tasks");
                constexpr const auto Timeout = std::to_array("timeout");
                constexpr const auto StartDelayMs = std::to_array("start delay ms");
                constexpr const auto IsBlocking = std::to_array("blocking");
                constexpr const auto W8AfterCompleted = std::to_array("wait after completed");
                constexpr const auto Dependencies = std::to_array("dependencies");
            } // namespace Task
            namespace Operation {
                constexpr const auto Name = Common::Name;
                constexpr const auto TaskList = std::to_array("task list");
                constexpr const auto StartingTaskId = std::to_array("starting task id");
                constexpr const auto EndTaskId = std::to_array("end task id");
            } // namespace Operation
        } // namespace Name
        namespace Description {
            namespace Task {
                constexpr const auto Id = std::to_array("id of the task");
                constexpr const auto OpType = std::to_array("the operation type");
                constexpr const auto NextTaskList = std::to_array("tasks list (ids) that has to be process after this (optional)");
                constexpr const auto Timeout = std::to_array("timeout as ms (optional)");
                constexpr const auto StartDelayMs = std::to_array("start delay ms (optional)");
                constexpr const auto IsBlocking = std::to_array("if the failing of this task has to block the procedure chain");
                constexpr const auto W8AfterCompleted = std::to_array("if after this tasks successfully end it has to be waited to process the new tasks layer");
                constexpr const auto Dependencies = std::to_array("list of dependencies (tasks' id) that this task has to w8 before start (optional)");
            } // namespace Task
            namespace Operation {
                constexpr const auto Name = std::to_array("task's name that represents the task (consider it as a label)");
                constexpr const auto TaskList = std::to_array("list of tasks that represents a procedure");
                constexpr const auto StartingTaskId = std::to_array("list of task ids from which the procedure has to start");
                constexpr const auto EndTaskId = std::to_array("list of task ids after which the procedure would be considered ended");
            } // namespace Operation
            namespace Warning {
                constexpr const auto Id = std::to_array("Task id has to be unique in the same procedure");
            } // namespace Warnings
            namespace Group {
                constexpr const auto Procedure = std::to_array("Procedure");
                constexpr const auto Task = std::to_array("Task");
                constexpr const auto Warning = std::to_array("Warning");
                constexpr const auto OperationMap = std::to_array("Operation types");
            } // namespace Group
            namespace OperationType {
                namespace Name {
                    constexpr const auto Value = std::to_array("value");
                    constexpr const auto Name = OperationConverterNs::Json::Name::Common::Name;
                    constexpr const auto Description = OperationConverterNs::Json::Name::Common::Description;
                } // namespace Name
                namespace Description {
                    constexpr const auto StartMeasur = std::to_array("todo");
                    constexpr const auto AbortMeasure = std::to_array("todo");
                    constexpr const auto LoadSample = std::to_array("todo");
                    constexpr const auto LoadRinse = std::to_array("todo");
                    constexpr const auto UnloadSample = std::to_array("todo");
                    constexpr const auto UnloadRinse = std::to_array("todo");
                    constexpr const auto WasteFromSample = std::to_array("todo");
                    constexpr const auto WasteFromRinse = std::to_array("todo");
                    constexpr const auto EmptyPath = std::to_array("todo");
                    constexpr const auto Avvinamento = std::to_array("todo");
                    constexpr const auto PolispecReferences = std::to_array("todo");
                    constexpr const auto PolispecMeasure = std::to_array("todo");
                    template <OperationTaskFactory::Type Type_>
                    [[nodiscard]] static consteval auto get() noexcept {
                        using OpTaskT = OperationTaskFactory::Type;
                        if constexpr (Type_ == OpTaskT::StartMeasure) {
                            return StartMeasur;
                        } else if constexpr (Type_ == OpTaskT::AbortMeasure) {
                            return AbortMeasure;
                        } else if constexpr (Type_ == OpTaskT::LoadSample) {
                            return LoadSample;
                        } else if constexpr (Type_ == OpTaskT::LoadRinse) {
                            return LoadRinse;
                        } else if constexpr (Type_ == OpTaskT::UnloadSample) {
                            return UnloadSample;
                        } else if constexpr (Type_ == OpTaskT::UnloadRinse) {
                            return UnloadRinse;
                        } else if constexpr (Type_ == OpTaskT::WasteFromSample) {
                            return WasteFromSample;
                        } else if constexpr (Type_ == OpTaskT::WasteFromRinse) {
                            return WasteFromRinse;
                        } else if constexpr (Type_ == OpTaskT::EmptyPath) {
                            return EmptyPath;
                        } else if constexpr (Type_ == OpTaskT::Avvinamento) {
                            return Avvinamento;
                        } else if constexpr (Type_ == OpTaskT::PolispecReferences) {
                            return PolispecReferences;
                        } else if constexpr (Type_ == OpTaskT::PolispecMeasure) {
                            return PolispecMeasure;
                        } else {
                            static_assert(false, "Umanaged enum");
                        }
                    }
                } // namespace Description
            } // namespace OperationType
            template <OperationTaskFactory::Type TypeT> [[nodiscard]] static QJsonObject operationType() {
                namespace ToStrConv = TemplateDefines::Conversion;
                namespace OpTName = OperationType::Name;
                namespace OpTDescr = OperationType::Description;
                QJsonObject res;
                res[ToStrConv::toQString(OpTName::Value)] = static_cast<int>(TypeT);
                res[ToStrConv::toQString(OpTName::Name)] = QLatin1String(OperationTaskFactory::toString<TypeT>());
                res[ToStrConv::toQString(OpTName::Description)] = ToStrConv::toQString(OpTDescr::get<TypeT>());
                return res;
            }
        } // namespace Description
    } // namespace Json

} // namespace OperationConverter


class OperationProcedureConverter {

public:

    enum class Type {
        Json
    };

    OperationProcedureConverter() = delete;

    [[nodiscard]] static std::optional<OperationProcedure *> convertFromJsonProcedure(const QJsonObject &val,
                                                                                      OperationProcedureFactory::PlcTaskTernary &plcManagers,
                                                                                      InstrumentAcquisitionManager &man) noexcept;
    [[nodiscard]] static QJsonObject convertToJson(const OperationProcedure &val) noexcept;

    // examples
    [[nodiscard]] static QJsonObject exampleProcedure() noexcept;
    [[nodiscard]] static QJsonObject documentation() noexcept;

private:

    template <typename F, typename... Args>
    struct ApplyAtEnd {
        F func;
        std::tuple<Args...> args;
        bool exeAtDestruction = true;
        ApplyAtEnd() = delete;

        ApplyAtEnd(F && func_, Args&&... args_)
            : func(std::forward<F>(func_)), args(std::forward<Args>(args_)...) {}
        ~ApplyAtEnd() {
            if (exeAtDestruction) {
                std::apply(func, args);
            }
        }
    };
    using TaskIdList = QList<OperationTask::IdT>;
    using TaskIdPtrMap = QHash<OperationTask::IdT, OperationTask *>;
    struct TaskConverterFrom {
        std::optional<TaskIdList> dependeciesId;
        std::optional<TaskIdList> nextStepId;
        std::optional<OperationTask *> task;
        void setDependeciesId(const TaskIdList &list) noexcept { dependeciesId = std::optional{list}; }
        void setNextStepId(const TaskIdList &list) noexcept { nextStepId = std::optional{list}; }
        [[nodiscard]] bool isValid() const noexcept { return task.has_value(); }
        [[nodiscard]] bool hasNextStep() const noexcept { return nextStepId.has_value(); }
        [[nodiscard]] bool hasDependecies() const noexcept { return dependeciesId.has_value(); }
        [[nodiscard]] const auto & dependecyIds() const noexcept { return dependeciesId; }
        [[nodiscard]] const auto & nextStepIds() const noexcept { return nextStepId; }

        void deletePointer() noexcept { delete task.value(); }
    };
    struct ProcedureInitializer {
        TaskIdList startTaskIdList;
        TaskIdList endTaskIdList;
        QString name;
        QList<TaskConverterFrom> tasks;

        void setStartTaskId(const TaskIdList &val) noexcept { startTaskIdList = val; }
        void setEndTaskId(const TaskIdList &val) noexcept { endTaskIdList = val; }
        void setProcedureName(const QString &val) noexcept { name = val; }
    };

    [[nodiscard]] static std::optional<OperationTask::TaskList> taskList(const TaskIdPtrMap & refMap, const TaskIdList taskIds) noexcept;
    [[nodiscard]] static bool bindTask(const TaskIdPtrMap & refMap, const TaskConverterFrom & task) noexcept;
    template <auto Fn4CheckConverter, auto Fn4CheckTask, auto Fn4SetTask, auto GetTaskList>
    [[nodiscard]] static bool bindTaskList(const TaskIdPtrMap & refMap, const TaskConverterFrom & taskScheme) noexcept;

    // JSON
    [[nodiscard]] static bool procedureInitializer(const QJsonObject &val, ProcedureInitializer &initializer) noexcept;
    [[nodiscard]] static auto getRaii(ProcedureInitializer &initializer) noexcept;
    [[nodiscard]] static bool taskFrom(const QJsonArray &jsArr, TaskIdPtrMap &taskMap, ProcedureInitializer &initializer, OperationProcedureFactory::PlcTaskTernary &plcManagers, InstrumentAcquisitionManager &man) noexcept;
    template <bool IsOptional, auto Key, typename Obj, typename CallFn>
    [[nodiscard]] static bool assignFromJson(const QJsonObject &jsObj, Obj &obj, CallFn callFn) noexcept
    {
        constexpr std::nullopt_t NoValidator = std::nullopt;
        return assignFromJson<IsOptional, Key>(jsObj, obj, callFn, NoValidator);
    }
    template <bool IsOptional, auto Key, typename Obj, typename CallFn, typename Validator>
    [[nodiscard]] static bool assignFromJson(const QJsonObject &jsObj, Obj &obj, CallFn callFn, Validator validator) noexcept {
        namespace StrConv = TemplateDefines::Conversion;
        if (!jsObj.contains(StrConv::toQString(Key))) {
            return IsOptional;
        }

        using InputTuple = TemplateDefines::Traits::CallableFn::input_t<CallFn>;
        using T = std::decay_t<std::tuple_element_t<0, InputTuple>>;

        QJsonValue val = jsObj[StrConv::toQString(Key)];

        if constexpr (!MyConcept::IsStringLike<T> // escludo le stringhe altrimenti vengono considerate come container di char
                      && MyConcept::IsAContainer<T>) { // branch container
            if (!val.isArray()) {
                return false;
            }
            QJsonArray arr = val.toArray();
            T setter;
            setter.reserve(arr.size());

            using ContainedT = typename T::value_type;
            using ConvertT = std::remove_cvref_t<TemplateDefines::Traits::get_convert_type_for_possible_enum_t<ContainedT>>;

            for (const QJsonValue& arrVal : std::as_const(arr)) {
                QVariant itemVar = arrVal.toVariant();
                if (!itemVar.convert(QMetaType::fromType<ConvertT>())) {
                    return false;
                }

                auto converted = itemVar.value<ConvertT>();

                // Applica validatore su ogni elemento
                if constexpr (!std::is_same_v<Validator, std::nullopt_t>) {
                    static_assert(std::is_invocable_r_v<bool, Validator, decltype(converted)>,
                                  "invalid validator defined");
                    if (!std::invoke(validator, converted)) {
                        return false;
                    }
                }

                setter.append(static_cast<ContainedT>(converted));
            }
            std::invoke(callFn, obj, setter);
            return true;
        } else { // branch valore singolo
            constexpr bool IsOptionalT = TemplateDefines::Traits::is_std_optional_v<T>;
            using NoOptionalT = std::conditional_t<IsOptionalT, TemplateDefines::Traits::optional_value_t<T>, T>;
            using ConvertT = std::remove_cvref_t<TemplateDefines::Traits::get_convert_type_for_possible_enum_t<NoOptionalT>>;

            QVariant valVar = val.toVariant();
            if (!valVar.convert(QMetaType::fromType<ConvertT>())) {
                return false;
            }
            auto valConverted = valVar.value<ConvertT>();
            if constexpr (!std::is_same_v<Validator, std::nullopt_t>) {
                static_assert(std::is_invocable_r_v<bool, Validator, decltype(valConverted)>,
                              "invalid validator defined");
                if (!std::invoke(validator, valConverted)) {
                    return false;
                }
            }

            if constexpr (IsOptionalT) {
                std::invoke(callFn, obj, std::optional{static_cast<NoOptionalT>(valConverted)});
            } else {
                std::invoke(callFn, obj, static_cast<NoOptionalT>(valConverted));
            }
            return true;
        }
    }
    // - to
    [[nodiscard]] static QJsonObject convertToJson(const OperationTask &val) noexcept;
    // - from
    [[nodiscard]] static TaskConverterFrom convertFromJsonTask(const QJsonObject &val,
                                                               OperationProcedureFactory::PlcTaskTernary &plcManagers,
                                                               InstrumentAcquisitionManager &man) noexcept;

    // ------------------------------ //
    // EXAMPLE
    // ------------------------------ //
    [[nodiscard]] static QJsonObject procedureExample() noexcept;
    [[nodiscard]] static QJsonObject taskDescription() noexcept;
    [[nodiscard]] static QJsonObject procedureDescription() noexcept;
    [[nodiscard]] static QJsonArray operationTypeLegend() noexcept;
    template <OperationTaskFactory::Type OpType, bool IsBlocking, bool Has2W8, bool HasTimeout>
    [[nodiscard]] static OperationTask * exampleTask() noexcept;
    template <OperationTaskFactory::Type... Ts>
    [[nodiscard]] static QJsonArray makeOperationTypesArray() noexcept {
        namespace Description = OperationConverterNs::Json::Description;
        QJsonArray arr;
        (arr.append(Description::operationType<Ts>()), ...);
        return arr;
    }
    template <auto Key, auto Val> static void addKeyVal(QJsonObject &obj) noexcept {
        namespace StrConv = TemplateDefines::Conversion;
        obj[StrConv::toQString(Key)] = StrConv::toQString(Val);
    }
};


inline std::optional<OperationTask::TaskList> OperationProcedureConverter::taskList(const TaskIdPtrMap &refMap, const TaskIdList taskIds) noexcept
{
    OperationTask::TaskList res;
    res.reserve(taskIds.size());
    for (auto taskId : std::as_const(taskIds)) {
        if (!refMap.contains(taskId)) {
            return std::nullopt;
        }
        auto *task = refMap[taskId];
        Q_ASSERT(!res.contains(task)); // non è critica come condizione e viene cotrollata altrove
        res.append(task);
    }
    return std::optional{res};
}

inline bool OperationProcedureConverter::bindTask(const TaskIdPtrMap &refMap, const TaskConverterFrom &task) noexcept
{
    Q_ASSERT(task.isValid());

    return bindTaskList<&TaskConverterFrom::hasDependecies, &TaskConverterFrom::dependecyIds,
                        [](const OperationTask * task) -> bool { return !task->hasDependencies(); },
                        &OperationTask::setDependencies>(refMap, task)
           && bindTaskList<&TaskConverterFrom::hasNextStep, &TaskConverterFrom::nextStepIds,
                           [](const OperationTask * task) -> bool { return !task->hasNext(); },
                           &OperationTask::setNextStep>(refMap, task);

}

inline bool OperationProcedureConverter::procedureInitializer(const QJsonObject &val, ProcedureInitializer &initializer) noexcept
{
    namespace OpKeyName = OperationConverterNs::Json::Name::Operation;
    namespace StrConv = TemplateDefines::Conversion;
    QJsonValue taskListVal = val[StrConv::toQString(OpKeyName::TaskList)];
    return val.contains(StrConv::toQString(OpKeyName::TaskList)) && taskListVal.isArray()
           && assignFromJson<true, OpKeyName::StartingTaskId>(val, initializer, &ProcedureInitializer::setStartTaskId)
           && assignFromJson<true, OpKeyName::EndTaskId>(val, initializer, &ProcedureInitializer::setEndTaskId)
           && assignFromJson<false, OpKeyName::Name>(val, initializer, &ProcedureInitializer::setProcedureName);
}

inline bool OperationProcedureConverter::taskFrom(const QJsonArray &jsArr, TaskIdPtrMap &taskMap,
                                                  ProcedureInitializer &initializer, OperationProcedureFactory::PlcTaskTernary &plcManagers,
                                                  InstrumentAcquisitionManager &man) noexcept
{
    for (const QJsonValue &taskObj : jsArr) {
        if (!taskObj.isObject()) { // deve essere un oggetto
            return false;
        }
        TaskConverterFrom task = convertFromJsonTask(taskObj.toObject(), plcManagers, man);
        if (!task.isValid()
            || taskMap.contains(task.task.value()->id())) {
            return false;
        }
        auto *taskPtr = task.task.value();
        taskMap.insert(taskPtr->id(), taskPtr);
        initializer.tasks.append(std::move(task));
    }
    return true;
}

inline auto OperationProcedureConverter::getRaii(ProcedureInitializer &initializer) noexcept
{
    return ApplyAtEnd{ [&initializer]() -> void {
        std::for_each(initializer.tasks.begin(), initializer.tasks.end(),
                      [](TaskConverterFrom &setup) -> void { setup.deletePointer(); });
    } };
}

inline QJsonObject OperationProcedureConverter::convertToJson(const OperationTask &val) noexcept
{
    QJsonObject res;
    namespace TaskKeyName = OperationConverterNs::Json::Name::Task;
    namespace StrConv = TemplateDefines::Conversion;
    res[StrConv::toQString(TaskKeyName::Id)] = val.id();
    res[StrConv::toQString(TaskKeyName::OpType)] = val.type();
    res[StrConv::toQString(TaskKeyName::IsBlocking)] = val.isBlocking();
    res[StrConv::toQString(TaskKeyName::W8AfterCompleted)] = val.waitAfterCompleted();

    // optionali
    if (val.timeoutMs().has_value()) {
        res[StrConv::toQString(TaskKeyName::Timeout)] = val.timeoutMs().value();
    }
    if (val.startDelayMs().has_value()) {
        res[StrConv::toQString(TaskKeyName::StartDelayMs)] = val.startDelayMs().value();
    }

    // multidimentional
    if (val.hasNext()) { // scrivo la lista degli step successivi
        QJsonArray arr;
        for (const OperationTask *nextTask : val.nextTaskC().value()) {
            arr.append(nextTask->id());
        }
        res[StrConv::toQString(TaskKeyName::NextTaskList)] = arr;
    }

    if (val.hasDependencies()) {
        QJsonArray arr;
        for (const OperationTask *dependencies : val.dependenciesC().value()) {
            arr.append(dependencies->id());
        }
        res[StrConv::toQString(TaskKeyName::Dependencies)] = arr;
    }

    return res;
}

inline QJsonObject OperationProcedureConverter::taskDescription() noexcept
{
    QJsonObject res;
    namespace TaskKeyName = OperationConverterNs::Json::Name::Task;
    namespace TaskDescr = OperationConverterNs::Json::Description::Task;
    namespace StrConv = TemplateDefines::Conversion;
    addKeyVal<TaskKeyName::Id, TaskDescr::Id>(res);
    addKeyVal<TaskKeyName::OpType, TaskDescr::OpType>(res);
    addKeyVal<TaskKeyName::IsBlocking, TaskDescr::IsBlocking>(res);
    addKeyVal<TaskKeyName::W8AfterCompleted, TaskDescr::W8AfterCompleted>(res);
    addKeyVal<TaskKeyName::Timeout, TaskDescr::Timeout>(res);
    addKeyVal<TaskKeyName::StartDelayMs, TaskDescr::StartDelayMs>(res);
    addKeyVal<TaskKeyName::NextTaskList, TaskDescr::NextTaskList>(res);
    addKeyVal<TaskKeyName::Dependencies, TaskDescr::Dependencies>(res);
    return res;
}

inline QJsonObject OperationProcedureConverter::procedureDescription() noexcept
{
    namespace OpKeyName = OperationConverterNs::Json::Name::Operation;
    namespace OpDescription = OperationConverterNs::Json::Description::Operation;
    QJsonObject res;
    addKeyVal<OpKeyName::Name, OpDescription::Name>(res);
    addKeyVal<OpKeyName::TaskList, OpDescription::TaskList>(res);
    addKeyVal<OpKeyName::StartingTaskId, OpDescription::StartingTaskId>(res);
    addKeyVal<OpKeyName::EndTaskId, OpDescription::EndTaskId>(res);
    return res;
}

inline QJsonArray OperationProcedureConverter::operationTypeLegend() noexcept
{
    using OpT = OperationTaskFactory::Type;
    return makeOperationTypesArray<
        OpT::StartMeasure, OpT::AbortMeasure, OpT::LoadSample,
        OpT::LoadRinse, OpT::UnloadSample, OpT::UnloadRinse,
        OpT::WasteFromSample, OpT::WasteFromRinse, OpT::EmptyPath,
        OpT::Avvinamento, OpT::PolispecReferences, OpT::PolispecMeasure
        >();
}

inline QJsonObject OperationProcedureConverter::exampleProcedure() noexcept
{
    using OpT = OperationTaskFactory::Type;

    // Operation | IsBlock | Has2W8 | HasTimeout
    OperationTask * loadSampl = exampleTask<OpT::LoadSample, true, false, false>();
    OperationTask * poliRef = exampleTask<OpT::PolispecReferences, true, false, false>();
    OperationTask * poliMes = exampleTask<OpT::PolispecMeasure, true, false, true>();
    OperationProcedure::TaskList tasks {
        loadSampl, poliRef, poliMes,
        exampleTask<OpT::WasteFromSample, false, true, false>(),
        exampleTask<OpT::LoadRinse, false, false, false>(),
        exampleTask<OpT::EmptyPath, true, true, true>()
    };
    // definisco gli id
    for (int i = 0; i < tasks.size(); ++i) {
        OperationTask * task = tasks[i];
        task->setId(i);
    }

    // dipendenze e next layer per la parallelizzazione
    poliMes->setDependencies({loadSampl, poliRef});
    loadSampl->setNextStep({poliMes});
    poliRef->setNextStep({poliMes});
    // definisco la catena
    for (int i = 0; i < tasks.size() - 1; ++i) { // l'ultimo ovviamente non ha successivi
        OperationTask * task = tasks[i];
        if (!task->hasNext()) { // solo se non li ho già inizializzati
            task->setNextStep({tasks[i + 1]});
        }
    }

    OperationProcedure proc {
        tasks, // lista dei task
        {loadSampl, poliRef}, // lista di start
        {tasks.last()} // list di end
    };
    proc.setName(QLatin1String("Hello there... General Kenobi"));
    // Quando viene creata una procedure questa assume l'ownership del task (tramite una
    // dipendenza di ownership quindi si arrangia a killarli
    return convertToJson(proc);
}

inline QJsonObject OperationProcedureConverter::documentation() noexcept
{
    namespace DocKeyNs = OperationConverterNs::Json::Description::Group;
    namespace WarningNs = OperationConverterNs::Json::Description::Warning;
    namespace ToQStrNs = TemplateDefines::Conversion;
    QJsonObject res;
    res[ToQStrNs::toQString(DocKeyNs::Procedure)] = procedureDescription();
    res[ToQStrNs::toQString(DocKeyNs::Task)] = taskDescription();
    res[ToQStrNs::toQString(DocKeyNs::OperationMap)] = operationTypeLegend();
    addKeyVal<DocKeyNs::Warning, WarningNs::Id>(res); // dovessero cambiare toccherà fare una funzione o gestire un QJsonArray
    return res;
}

template <OperationTaskFactory::Type OpType, bool IsBlocking, bool Has2W8, bool HasTimeout>
inline OperationTask * OperationProcedureConverter::exampleTask() noexcept
{
    auto task = new OperationTask{};
    task->setType(OperationTaskFactory::toTaskType(OpType));
    task->setIsBlocking(IsBlocking);
    task->setWaitAfterCompleted(Has2W8);
    if (HasTimeout) {
        constexpr quint16 DefExampleTimeoutMs = 500;
        task->setTimeoutMs({DefExampleTimeoutMs});
    }
    return task;
}

inline QJsonObject OperationProcedureConverter::convertToJson(const OperationProcedure &val) noexcept
{
    namespace OpKeyName = OperationConverterNs::Json::Name::Operation;
    namespace StrConv = TemplateDefines::Conversion;
    QJsonObject res;
    res[StrConv::toQString(OpKeyName::Name)] = val.name();
    QJsonArray tasksList;
    for (const OperationTask *task : val.taskC()) {
        tasksList.append(convertToJson(*task));
    }
    res[StrConv::toQString(OpKeyName::TaskList)] = tasksList;
    QJsonArray startingTasks;
    for (const OperationTask *task : val.startingTaskC()) {
        startingTasks.append(task->id());
    }
    res[StrConv::toQString(OpKeyName::StartingTaskId)] = startingTasks;
    QJsonArray endTasks;
    for (const OperationTask *task : val.endTaskC()) {
        endTasks.append(task->id());
    }
    res[StrConv::toQString(OpKeyName::EndTaskId)] = endTasks;
    return res;
}

inline std::optional<OperationProcedure *> OperationProcedureConverter::convertFromJsonProcedure(const QJsonObject &val,
                                                                                                 OperationProcedureFactory::PlcTaskTernary &plcManagers,
                                                                                                 InstrumentAcquisitionManager &man) noexcept
{
    namespace OpKeyName = OperationConverterNs::Json::Name::Operation;
    namespace StrConv = TemplateDefines::Conversion;
    ProcedureInitializer initializer;

    if (!procedureInitializer(val, initializer)) {
        return std::nullopt;
    }

    ApplyAtEnd applyAtEnd = getRaii(initializer);

    // - Recupero i diversi task
    QJsonValue taskListVal = val[StrConv::toQString(OpKeyName::TaskList)];
    QJsonArray taskListArr = taskListVal.toArray();
    TaskIdPtrMap taskMap;
    if (!taskFrom(taskListArr, taskMap, initializer, plcManagers, man)) {
        return std::nullopt;
    }

    // - Aggancio i diversi nodi (binding)
    for (TaskConverterFrom &task : initializer.tasks) {
        if (!bindTask(taskMap, task)) {
            return std::nullopt;
        }
    }

    // Recupero le liste dei nodi di start e di end
    auto startTasksOp = taskList(taskMap, initializer.startTaskIdList);
    auto endTaskOp = taskList(taskMap, initializer.endTaskIdList);
    OperationProcedure::TaskList tasks;
    tasks.reserve(initializer.tasks.size());
    for (auto ele : initializer.tasks) {
        Q_ASSERT(ele.task.has_value());
        tasks.append(ele.task.value());
    }
    if (!OperationProcedure::isValidTaskSetup(tasks, startTasksOp.value(), endTaskOp.value())) {
        return std::nullopt;
    }

    auto *newOp = new OperationProcedure{initializer.name, tasks, startTasksOp.value(), endTaskOp.value()};
    applyAtEnd.exeAtDestruction = false;
    return std::optional{newOp};
}

inline OperationProcedureConverter::TaskConverterFrom OperationProcedureConverter::convertFromJsonTask(const QJsonObject &val,
                                                                                                       OperationProcedureFactory::PlcTaskTernary &plcManagers,
                                                                                                       InstrumentAcquisitionManager &man) noexcept {
    Q_ASSERT(plcManagers.isInitialized());
    namespace TaskKeyName = OperationConverterNs::Json::Name::Task;
    namespace StrConv = TemplateDefines::Conversion;
    TaskConverterFrom res;
    if (!val.contains(StrConv::toQString(TaskKeyName::OpType))) {
        return res;
    }

    auto temp = val[StrConv::toQString(TaskKeyName::OpType)];
    if (!temp.isDouble()) {
        return res;
    }
    auto taskType = temp.toInteger();
    if (!OperationTaskFactory::canConvertToType(taskType)) {
        return res;
    }
    auto taskList = OperationProcedureFactory::taskListFrom(
        {static_cast<OperationTaskFactory::Type>(taskType)}, // creo una lista da un unico elemento
        std::optional(plcManagers),
        std::optional(&man)
        );
    if (taskList.isEmpty()) {
        return res;
    }
    Q_ASSERT_X(taskList.size() == 1, Q_FUNC_INFO, "Problem in task definition");
    res.task = std::optional{taskList.first()};
    ApplyAtEnd applyAtEnd { [&res]() -> void { delete res.task.value(); } };
    OperationTask *task_ = res.task.value();

    bool succeed = assignFromJson<false, TaskKeyName::Id>(val, task_, &OperationTask::setId)
                   && assignFromJson<false, TaskKeyName::IsBlocking>(val, task_, &OperationTask::setIsBlocking)
                   && assignFromJson<false, TaskKeyName::W8AfterCompleted>(val, task_, &OperationTask::setWaitAfterCompleted)
                   && assignFromJson<true, TaskKeyName::Timeout>(val, task_, &OperationTask::setTimeoutMs)
                   && assignFromJson<true, TaskKeyName::StartDelayMs>(val, task_, &OperationTask::setStartDelayMs)
                   && assignFromJson<true, TaskKeyName::NextTaskList>(val, res, &TaskConverterFrom::setNextStepId)
                   && assignFromJson<true, TaskKeyName::Dependencies>(val, res, &TaskConverterFrom::setDependeciesId);
    applyAtEnd.exeAtDestruction = !succeed;
    return res;
}

template <auto Fn4CheckConverter, auto GetTaskList, auto Fn4CheckTask, auto Fn4SetTask>
inline bool OperationProcedureConverter::bindTaskList(const TaskIdPtrMap &refMap, const TaskConverterFrom &taskScheme) noexcept
{
    using Fn4CheckC_T = decltype(Fn4CheckConverter);
    using Fn4CheckT_T = decltype(Fn4CheckTask);
    using Fn4SetT_T = decltype(Fn4SetTask);
    using GetTaskList_T = decltype(GetTaskList);
    static_assert(std::is_invocable_r_v<bool, Fn4CheckC_T, const TaskConverterFrom &>, "Invalid Fn4CheckConverter function");
    static_assert(std::is_invocable_r_v<bool, Fn4CheckT_T, const OperationTask *>, "Invalid Fn4CheckTask function");
    static_assert(std::is_invocable_v<Fn4SetT_T, OperationTask, const OperationTask::TaskList &>,
                  "Invalid Fn4SetTask function");
    static_assert(std::is_invocable_r_v<const std::optional<TaskIdList> &, GetTaskList_T, TaskConverterFrom>, "Invalid GetTaskList function");

    Q_ASSERT(taskScheme.isValid());
    if (std::invoke(Fn4CheckConverter, taskScheme)) {
        auto *task = taskScheme.task.value();
        Q_ASSERT(std::invoke(Fn4CheckTask, task));
        const std::optional<TaskIdList> &taskListId = std::invoke(GetTaskList, taskScheme);
        Q_ASSERT(taskListId.has_value());
        auto taskList_ = taskList(refMap, taskListId.value());
        if (!taskList_.has_value()) {
            return false;
        }
        std::invoke(Fn4SetTask, task, taskList_.value());
    }
    return true;
}
