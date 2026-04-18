# Минимальная версия CMake
cmake_minimum_required(VERSION 3.16)

# Название проекта и версия
project(guitarHero VERSION 1.0.0)

# Установка стандарта C++
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)  # Автоматическая обработка MOC
set(CMAKE_AUTORCC ON)  # Автоматическая обработка ресурсов
set(CMAKE_AUTOUIC ON)  # Автоматическая обработка UI файлов

# Поиск Qt пакетов
find_package(Qt6 REQUIRED COMPONENTS Widgets Core Gui)

# Добавление исполняемого файла
add_executable(guitarHero
    screensaver.h
    screensaver.cpp
    game_widget.h
    game_widget.cpp
    settings_dialog.h
    settings_dialog.cpp
    main.cpp
    resources.qrc
    )

# Линковка с Qt библиотеками
target_link_libraries(guitarHero
    Qt6::Widgets
    Qt6::Core
    Qt6::Gui
)

