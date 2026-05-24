#pragma once

#include <optional>
#include <algorithm>

#include <QObject>
#include <QHash>
#include <QString>
#include <QStringList>
#include <QList>

#include <template_defines.h>
#include "operation_procedure.h"

/**
 * @brief A keyed collection of OperationProcedure instances with a
 *        single-selection model.
 *
 * Procedures are stored by name and the manager keeps track of one
 * "selected" procedure. Add / replace / remove come in two compile-time
 * flavours via the @c NotContained4Sure / @c Contained4Sure parameters,
 * which skip the redundant containment check on the fast path. The
 * @c Emit parameter chooses whether the matching signal is fired (useful
 * to batch operations into a single emission).
 */
class ProcedureManager : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(ProcedureManager)

public:

    using ProcedureName        = std::optional<QString>;
    using ProcedureAndNamePair = std::pair<OperationProcedure*, ProcedureName>;
    using ProcedureMap         = QHash<QString, ProcedureAndNamePair>;

    // -------------------------------------------------------------------------
    // Pair accessors (free-function style for symmetry)
    // -------------------------------------------------------------------------

    static const OperationProcedure* procedureC(const ProcedureAndNamePair& val) noexcept { return val.first; }
    static const ProcedureName&      nameC(const ProcedureAndNamePair& val) noexcept      { return val.second; }
    static ProcedureName&            name(ProcedureAndNamePair& val) noexcept             { return val.second; }
    static OperationProcedure*       procedure(const ProcedureAndNamePair& val) noexcept  { return val.first; }

    static void deleteProcedure(ProcedureAndNamePair& val) noexcept { delete procedure(val); }
    static void deleteProcedure(QList<ProcedureAndNamePair>& val) noexcept {
        std::for_each(val.begin(), val.end(), [](auto& ele) -> void { deleteProcedure(ele); });
        val.clear();
    }

    explicit ProcedureManager(QObject* parent = nullptr) : QObject{parent} {}
    ~ProcedureManager() override { clearMap(); }

    // -------------------------------------------------------------------------
    // Read access
    // -------------------------------------------------------------------------

    [[nodiscard]] const ProcedureMap& procedureMap() const noexcept              { return m_procedureMap; }
    [[nodiscard]] const ProcedureAndNamePair& selectedProcedurePair() const noexcept { return m_selectedProcedure; }

    // -------------------------------------------------------------------------
    // Management
    // -------------------------------------------------------------------------

    // - add
    template <bool NotContained4Sure = false, bool Emit = true>
    [[nodiscard]] bool addProcedure(const ProcedureAndNamePair& val) noexcept;
    template <bool NotContained4Sure = false, bool Emit = true>
    [[nodiscard]] bool addProcedure(const QList<ProcedureAndNamePair>& val) noexcept;

    // - replace
    template <bool Contained4Sure = false, bool Emit = true>
    [[nodiscard]] bool replaceProcedure(const ProcedureAndNamePair& val) noexcept;
    template <bool Contained4Sure = false, bool Emit = true>
    [[nodiscard]] bool replaceProcedure(const QList<ProcedureAndNamePair>& val) noexcept;

    // - remove
    template <bool Emit = true>
    [[nodiscard]] QList<ProcedureAndNamePair> takeProcedure(const QStringList& val) noexcept;
    template <bool Emit = true>
    void removeProcedure(const QStringList& val) noexcept;
    void clear() noexcept;

    // - select
    bool selectProcedure(const QString& procName) noexcept;
    void unselectProcedure() noexcept {
        QtSupportHelperNs::set_value(ProcedureAndNamePair{}, m_selectedProcedure,
                                     &ProcedureManager::selectedProcedureChanged, this);
    }

    // -------------------------------------------------------------------------
    // Shortcut queries
    // -------------------------------------------------------------------------

    [[nodiscard]] std::size_t size() const noexcept { return m_procedureMap.size(); }
    [[nodiscard]] bool isEmpty() const noexcept     { return m_procedureMap.isEmpty(); }
    [[nodiscard]] bool hasSelection() const noexcept { return procedureC(m_selectedProcedure) != nullptr; }
    [[nodiscard]] const QString& selectedProcedureName() const noexcept {
        return nameC(selectedProcedurePair()).value();
    }
    [[nodiscard]] OperationProcedure* selectedOperationProcedure() noexcept {
        return procedure(selectedProcedurePair());
    }

signals:

    void procedureAdded(const QStringList&);
    void procedureAboutToBeRemoved(const QStringList&);
    void procedureReplaced(const QStringList&);
    void procedureRemoved();
    void aboutToClear();
    void procedureCleared();
    void selectedProcedureChanged();

private:

    void clearMap() noexcept;

    ProcedureMap         m_procedureMap;
    ProcedureAndNamePair m_selectedProcedure;
};

// -----------------------------------------------------------------------------
// Inline definitions
// -----------------------------------------------------------------------------

template <bool Emit>
inline void ProcedureManager::removeProcedure(const QStringList& val) noexcept
{
    auto listEle = takeProcedure<Emit>(val);
    deleteProcedure(listEle);
}

template <bool Emit>
inline QList<ProcedureManager::ProcedureAndNamePair>
ProcedureManager::takeProcedure(const QStringList& val) noexcept
{
    using Ele2RemT = std::conditional_t<Emit, QStringList, std::nullptr_t>;
    Ele2RemT eleToRemoved;
    QList<ProcedureAndNamePair> res;
    bool alreadyCheckedForCurr = !hasSelection(); // skip the selection check when no procedure is selected
    for (const auto& name : val) {
        if (m_procedureMap.contains(name)) {
            if (!alreadyCheckedForCurr && name == procedureC(selectedProcedurePair())->name()) {
                unselectProcedure();
                alreadyCheckedForCurr = true;
            }
            if constexpr (Emit) {
                eleToRemoved.append(name);
            } else {
                auto ele = m_procedureMap.take(name);
                Q_ASSERT_X(procedureC(ele) != nullptr, Q_FUNC_INFO, "Empty element found");
                res.append(std::move(ele));
            }
        }
    }
    if constexpr (Emit) {
        emit procedureAboutToBeRemoved(eleToRemoved);
        for (const auto& name : eleToRemoved) {
            auto ele = m_procedureMap.take(name);
            Q_ASSERT_X(procedureC(ele) != nullptr, Q_FUNC_INFO, "Empty element found");
            res.append(std::move(ele));
        }
        emit procedureRemoved();
    }
    return res;
}

template <bool Contained4Sure, bool Emit>
inline bool ProcedureManager::replaceProcedure(const ProcedureAndNamePair& val) noexcept
{
    const auto* proc = procedureC(val);
    if (proc == nullptr) {
        return false;
    }
    if constexpr (!Contained4Sure) {
        if (!m_procedureMap.contains(proc->name())) {
            constexpr bool NotContained = true;
            constexpr bool EmitSignal   = true;
            return addProcedure<NotContained, EmitSignal>(val);
        }
    }
    constexpr bool EmitPartialSignal = false;
    removeProcedure<EmitPartialSignal>({proc->name()});
    constexpr bool NotContained = true;
    addProcedure<NotContained, EmitPartialSignal>(val);
    if constexpr (Emit) {
        emit procedureReplaced({proc->name()});
    }
    return true;
}

template <bool NotContained4Sure, bool Emit>
inline bool ProcedureManager::addProcedure(const QList<ProcedureAndNamePair>& val) noexcept
{
    // Compile-time selection of working storage.
    using Proc2AddContT = std::conditional_t<
        NotContained4Sure,
        const QList<ProcedureAndNamePair>*, // input ref directly
        QList<ProcedureAndNamePair>          // filtered copy of the input
        >;
    using Proc2ReplaceContT = std::conditional_t<
        NotContained4Sure,
        std::nullptr_t,
        QList<ProcedureAndNamePair>
        >;

    Proc2AddContT     eleToAdd;
    Proc2ReplaceContT eleToReplace;
    if constexpr (NotContained4Sure) {
        eleToAdd = &val;
    } else {
        for (const ProcedureAndNamePair& ele : val) {
            const auto* proc = procedureC(ele);
            if (m_procedureMap.contains(proc->name())) {
                eleToReplace.append(ele);
            } else {
                eleToAdd.append(ele);
            }
        }
    }

    // Add phase
    bool allOk = true;
    for (const auto& ele : eleToAdd) {
        constexpr bool NotContained = true;
        constexpr bool EmitSignal   = false;
        allOk = addProcedure<NotContained, EmitSignal>(ele) && allOk;
    }
    if constexpr (Emit) {
        emit procedureAdded(eleToAdd);
    }
    if constexpr (!NotContained4Sure) {
        constexpr bool Contained   = true;
        constexpr bool EmitSignal  = true;
        allOk = replaceProcedure<Contained, EmitSignal>(eleToReplace) && allOk;
    }
    return allOk;
}

template <bool NotContained4Sure, bool Emit>
inline bool ProcedureManager::addProcedure(const ProcedureAndNamePair& val) noexcept
{
    auto* procPtr = procedure(val);
    // Reject the pair if it carries no procedure.
    if (procPtr == nullptr) {
        return false;
    }
    procPtr->setParent(this);
    const QString& name = procPtr->name();
    if constexpr (!NotContained4Sure) {
        if (m_procedureMap.contains(name)) { // need a replace, not an add
            replaceProcedure<Emit>(val);
            return true;
        }
    }
    m_procedureMap[name] = val;
    if constexpr (Emit) {
        emit procedureAdded({name});
    }
    return true;
}
