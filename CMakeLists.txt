 # Минимальная версия CMake
cmake_minimum_required(VERSION 3.16)

# Название проекта и версия
project(guitarHero VERSION 1.0)

# Установка стандарта C++
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)  # Автоматическая обработка MOC
set(CMAKE_AUTORCC ON)  # Автоматическая обработка ресурсов
set(CMAKE_AUTOUIC ON)  # Автоматическая обработка UI файлов

# Поиск Qt пакетов
find_package(Qt6 REQUIRED COMPONENTS Widgets Core Gui Multimedia Sql)

# Добавление исполняемого файла
add_executable(guitarHero
    game_widget.h
    game_widget.cpp
    main_window.h
    main_window.cpp
    menu_widget.h
    menu_widget.cpp
    high_scores_widget.h
    high_scores_widget.cpp
    database_manager.h
    database_manager.cpp
    main.cpp
    resources.qrc
    options_widget.cpp
    options_widget.h
    song_select_widget.h
    song_select_widget.cpp
    )

# Линковка с Qt библиотеками
target_link_libraries(guitarHero
    Qt6::Widgets
    Qt6::Core
    Qt6::Gui
    Qt6::Multimedia
    Qt6::Sql
)

