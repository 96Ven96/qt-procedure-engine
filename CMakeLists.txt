cmake_minimum_required(VERSION 3.16)
project(StateMachineProcedure VERSION 1.0 LANGUAGES CXX)

# ──────────────────────────────────────────────────────────────────────────────
# TemplateHelper companion toolkit (sibling directory)
# ──────────────────────────────────────────────────────────────────────────────
if (NOT TARGET TemplateHelper)
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../TemplateHelper" TemplateHelper_build)
endif()

# ──────────────────────────────────────────────────────────────────────────────
# Qt — auto-detects Qt6 (preferred) or Qt5
# ──────────────────────────────────────────────────────────────────────────────
find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Core)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Core)

# ──────────────────────────────────────────────────────────────────────────────
# StateMachineProcedure — compiled STATIC library (Q_OBJECT, needs MOC)
#
# Usage:
#   target_link_libraries(MyTarget PRIVATE StateMachineProcedure::StateMachineProcedure)
# ──────────────────────────────────────────────────────────────────────────────
add_library(StateMachineProcedure STATIC
    procedure_manager.cpp
    operation_task.h
    operation_procedure.h
    procedure_manager.h
)
add_library(StateMachineProcedure::StateMachineProcedure ALIAS StateMachineProcedure)

set_target_properties(StateMachineProcedure PROPERTIES AUTOMOC ON)

target_compile_features(StateMachineProcedure PUBLIC cxx_std_20)
target_include_directories(StateMachineProcedure PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# TemplateHelper::Qt already propagates Qt::Core transitively.
target_link_libraries(StateMachineProcedure PUBLIC
    TemplateHelper::Qt
)
