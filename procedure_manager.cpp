#include "procedure_manager.h"

void ProcedureManager::clear() noexcept
{
    if (isEmpty()) {
        return;
    }
    if (hasSelection()) {
        unselectProcedure();
    }
    emit aboutToClear();
    clearMap();
    emit selectedProcedureChanged();
}

bool ProcedureManager::selectProcedure(const QString& procName) noexcept
{
    if (!m_procedureMap.contains(procName)) {
        return false;
    }
    QtSupportHelperNs::set_value(m_procedureMap[procName], m_selectedProcedure,
                                 &ProcedureManager::selectedProcedureChanged, this);
    return true;
}

void ProcedureManager::clearMap() noexcept
{
    for (auto& ele : m_procedureMap) {
        deleteProcedure(ele);
    }
    m_procedureMap.clear();
}
