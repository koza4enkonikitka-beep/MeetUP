cmake_minimum_required(VERSION 3.22)

project(MeetUP VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

option(MEETUP_BUILD_TESTS "Build MeetUP domain tests" OFF)
set(SQLCIPHER_ROOT "" CACHE PATH "SQLCipher installation prefix")
set(SQLCIPHER_EXTRA_LIBRARIES "" CACHE STRING "Additional SQLCipher link libraries")
set(MEETUP_OAUTH_CLIENT_ID "" CACHE STRING "Optional embedded Google OAuth Client ID")
set(MEETUP_OAUTH_CLIENT_SECRET "" CACHE STRING "Optional embedded Google OAuth Client Secret")
set(MEETUP_YANDEX_CLIENT_ID "" CACHE STRING "Optional embedded Yandex OAuth Client ID")
set(MEETUP_YANDEX_CLIENT_SECRET "" CACHE STRING "Optional embedded Yandex OAuth Client Secret")
set(MEETUP_SCRIPT_URL "https://script.google.com/macros/s/AKfycbwg1Doa3umwzpdrwI0nBHre3_HRx6J5cI0A4v6789PGClJzqDpgY2Xi7GISuf7OVL051w/exec" CACHE STRING "Shared MeetUP Apps Script web app URL")

find_package(Qt6 6.5 REQUIRED COMPONENTS Quick QuickControls2 QuickDialogs2 Network Multimedia)
qt_standard_project_setup(REQUIRES 6.5)

include(FetchContent)

# Если зависимость уже склонирована в third_party/<dir>, используем её
# и не обращаемся к сети (полезно при нестабильном соединении).
function(meetup_use_local_dep dep_name dir_name)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/${dir_name}/.git")
        string(TOUPPER "${dep_name}" dep_upper)
        set(FETCHCONTENT_SOURCE_DIR_${dep_upper}
            "${CMAKE_CURRENT_SOURCE_DIR}/third_party/${dir_name}"
            CACHE PATH "Local copy of ${dep_name}" FORCE)
        message(STATUS "MeetUP: using local copy of ${dep_name} from third_party/${dir_name}")
    endif()
endfunction()
meetup_use_local_dep(qrcodegen QR-Code-generator)
meetup_use_local_dep(argon2 phc-winner-argon2)
meetup_use_local_dep(zxing zxing-cpp)

# CMake 3.30+: прямой вызов FetchContent_Populate устарел, разрешаем временно.
if(POLICY CMP0169)
    cmake_policy(SET CMP0169 OLD)
endif()

FetchContent_Declare(qrcodegen
    GIT_REPOSITORY https://github.com/nayuki/QR-Code-generator.git
    GIT_TAG v1.8.0
    GIT_SHALLOW TRUE)
FetchContent_GetProperties(qrcodegen)
if(NOT qrcodegen_POPULATED)
    FetchContent_Populate(qrcodegen)
endif()
add_library(qrcodegen STATIC ${qrcodegen_SOURCE_DIR}/cpp/qrcodegen.cpp)
target_include_directories(qrcodegen PUBLIC ${qrcodegen_SOURCE_DIR}/cpp)

FetchContent_Declare(argon2
    GIT_REPOSITORY https://github.com/P-H-C/phc-winner-argon2.git
    GIT_TAG 20190702
    GIT_SHALLOW TRUE)
FetchContent_GetProperties(argon2)
if(NOT argon2_POPULATED)
    FetchContent_Populate(argon2)
endif()
add_library(argon2 STATIC
    ${argon2_SOURCE_DIR}/src/argon2.c
    ${argon2_SOURCE_DIR}/src/core.c
    ${argon2_SOURCE_DIR}/src/blake2/blake2b.c
    ${argon2_SOURCE_DIR}/src/encoding.c
    ${argon2_SOURCE_DIR}/src/ref.c
    ${argon2_SOURCE_DIR}/src/thread.c)
target_include_directories(argon2 PUBLIC ${argon2_SOURCE_DIR}/include PRIVATE ${argon2_SOURCE_DIR}/src)
target_compile_definitions(argon2 PRIVATE ARGON2_NO_THREADS)

set(ZXING_READERS ON CACHE BOOL "" FORCE)
set(ZXING_WRITERS OFF CACHE BOOL "" FORCE)
set(ZXING_EXPERIMENTAL_API OFF CACHE BOOL "" FORCE)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
FetchContent_Declare(zxing
    GIT_REPOSITORY https://github.com/zxing-cpp/zxing-cpp.git
    GIT_TAG v2.2.1
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(zxing)

# SQLCipher. Если не найден и разрешён fallback — используем обычный SQLite
# (только для локальной отладки на ПК, без шифрования!).
option(MEETUP_ALLOW_PLAIN_SQLITE
    "Fallback to bundled unencrypted SQLite when SQLCipher is missing (DESKTOP DEBUG ONLY)"
    ON)
find_path(SQLCIPHER_INCLUDE_DIR sqlite3.h
    HINTS ${SQLCIPHER_ROOT} $ENV{SQLCIPHER_ROOT}
    PATH_SUFFIXES include)
find_library(SQLCIPHER_LIBRARY
    NAMES sqlcipher libsqlcipher
    HINTS ${SQLCIPHER_ROOT} $ENV{SQLCIPHER_ROOT}
    PATH_SUFFIXES lib lib64)
if(NOT SQLCIPHER_INCLUDE_DIR OR NOT SQLCIPHER_LIBRARY)
    if(MEETUP_ALLOW_PLAIN_SQLITE)
        message(WARNING "SQLCipher not found: building with UNENCRYPTED SQLite. "
                        "For encrypted builds compile SQLCipher and pass -DSQLCIPHER_ROOT=...")
        if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/sqlite/sqlite3.c")
            file(DOWNLOAD
                https://www.sqlite.org/2024/sqlite-amalgamation-3460100.zip
                ${CMAKE_CURRENT_BINARY_DIR}/sqlite-amalgamation.zip
                TIMEOUT 120)
            file(ARCHIVE_EXTRACT
                INPUT ${CMAKE_CURRENT_BINARY_DIR}/sqlite-amalgamation.zip
                DESTINATION ${CMAKE_CURRENT_BINARY_DIR}/sqlite-extract)
            file(COPY ${CMAKE_CURRENT_BINARY_DIR}/sqlite-extract/sqlite-amalgamation-3460100/
                DESTINATION ${CMAKE_CURRENT_SOURCE_DIR}/third_party/sqlite)
        endif()
        set(SQLCIPHER_INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/sqlite)
        add_library(sqlcipher_fallback STATIC ${CMAKE_CURRENT_SOURCE_DIR}/third_party/sqlite/sqlite3.c)
        target_include_directories(sqlcipher_fallback PUBLIC ${SQLCIPHER_INCLUDE_DIR})
        target_compile_definitions(sqlcipher_fallback PRIVATE
            SQLITE_ENABLE_FTS5 SQLITE_ENABLE_COLUMN_METADATA SQLITE_THREADSAFE=1)
        if(WIN32)
            target_link_libraries(sqlcipher_fallback PUBLIC ws2_32)
        endif()
        set(SQLCIPHER_LIBRARY sqlcipher_fallback)
        set(MEETUP_PLAIN_SQLITE ON)
        add_compile_definitions(MEETUP_PLAIN_SQLITE)
    else()
        message(FATAL_ERROR
            "SQLCipher not found. Build SQLCipher for your platform and configure with "
            "-DSQLCIPHER_ROOT=<prefix> (expected <prefix>/include/sqlite3.h and <prefix>/lib/libsqlcipher.*)")
    endif()
endif()
find_package(OpenSSL QUIET)

set(APP_SOURCES
    src/main.cpp
    src/Entities.h
    src/Crypto.h src/Crypto.cpp
    src/Database.h src/Database.cpp
    src/Models.h src/Models.cpp
    src/ValidationLogic.h src/ValidationLogic.cpp
    src/QrCodeItem.h src/QrCodeItem.cpp
    src/QrScanner.h src/QrScanner.cpp
    src/AndroidShare.h src/AndroidShare.cpp
    src/SheetsSync.h src/SheetsSync.cpp
    src/AppController.h src/AppController.cpp)

qt_add_executable(appMeetUP MANUAL_FINALIZATION ${APP_SOURCES})

set(QML_FILES
    qml/Main.qml
    qml/Theme.qml
    qml/components/AppButton.qml
    qml/components/IconButton.qml
    qml/components/StatChip.qml
    qml/components/EventDialog.qml
    qml/components/GuestDialog.qml
    qml/components/GuestDelegate.qml
    qml/components/TicketCard.qml
    qml/components/TicketDialog.qml
    qml/components/SyncDialog.qml
    qml/pages/LockPage.qml
    qml/pages/EventsPage.qml
    qml/pages/EventDetailsPage.qml
    qml/pages/ValidatorPage.qml)
set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(appMeetUP
    URI MeetUP
    VERSION 1.0
    QML_FILES ${QML_FILES}
    RESOURCES
        assets/icons/plus.svg
        assets/icons/edit.svg
        assets/icons/delete.svg
        assets/icons/share.svg
        assets/icons/cloud.svg
        assets/icons/scanner.svg
        assets/icons/back.svg
        assets/icons/people.svg
        assets/icons/close.svg
        assets/icons/check.svg
        assets/icons/cloud-white.svg
        assets/icons/scanner-white.svg
        assets/icons/back-white.svg
        assets/icons/edit-white.svg
        assets/icons/share-white.svg
        assets/icons/delete-white.svg
        assets/sounds/line_open.mp3
        assets/sounds/100-k-1-the-same-answer.mp3)

target_include_directories(appMeetUP PRIVATE src ${SQLCIPHER_INCLUDE_DIR})
if(MEETUP_OAUTH_CLIENT_ID AND MEETUP_OAUTH_CLIENT_SECRET)
    target_compile_definitions(appMeetUP PRIVATE
        MEETUP_OAUTH_CLIENT_ID="${MEETUP_OAUTH_CLIENT_ID}"
        MEETUP_OAUTH_CLIENT_SECRET="${MEETUP_OAUTH_CLIENT_SECRET}")
endif()
if(MEETUP_YANDEX_CLIENT_ID AND MEETUP_YANDEX_CLIENT_SECRET)
    target_compile_definitions(appMeetUP PRIVATE
        MEETUP_YANDEX_CLIENT_ID="${MEETUP_YANDEX_CLIENT_ID}"
        MEETUP_YANDEX_CLIENT_SECRET="${MEETUP_YANDEX_CLIENT_SECRET}")
endif()
if(MEETUP_SCRIPT_URL)
    target_compile_definitions(appMeetUP PRIVATE MEETUP_SCRIPT_URL="${MEETUP_SCRIPT_URL}")
endif()
target_link_libraries(appMeetUP PRIVATE
    Qt6::Quick Qt6::QuickControls2 Qt6::QuickDialogs2 Qt6::Network Qt6::Multimedia
    qrcodegen argon2 ZXing::ZXing
    ${SQLCIPHER_LIBRARY} ${SQLCIPHER_EXTRA_LIBRARIES})
if(OpenSSL_FOUND)
    target_link_libraries(appMeetUP PRIVATE OpenSSL::Crypto)
endif()

set_target_properties(appMeetUP PROPERTIES
    OUTPUT_NAME MeetUP
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE)

if(ANDROID)
    set_property(TARGET appMeetUP PROPERTY QT_ANDROID_PACKAGE_SOURCE_DIR
        ${CMAKE_CURRENT_SOURCE_DIR}/android)
    set_property(TARGET appMeetUP PROPERTY QT_ANDROID_MIN_SDK_VERSION 28)
    set_property(TARGET appMeetUP PROPERTY QT_ANDROID_COMPILE_SDK_VERSION 35)
    set_property(TARGET appMeetUP PROPERTY QT_ANDROID_TARGET_SDK_VERSION 35)
    set_property(TARGET appMeetUP PROPERTY QT_ANDROID_VERSION_CODE 30)
    set_property(TARGET appMeetUP PROPERTY QT_ANDROID_VERSION_NAME 1.0.29)
    set(ANDROID_EXTRA_LIBS)
    foreach(candidate ${SQLCIPHER_LIBRARY} ${OPENSSL_CRYPTO_LIBRARY} ${OPENSSL_SSL_LIBRARY})
        if(candidate MATCHES "\\.so(\\..*)?$")
            list(APPEND ANDROID_EXTRA_LIBS ${candidate})
        endif()
    endforeach()
    if(ANDROID_EXTRA_LIBS)
        set_property(TARGET appMeetUP PROPERTY QT_ANDROID_EXTRA_LIBS ${ANDROID_EXTRA_LIBS})
    endif()
endif()

qt_finalize_executable(appMeetUP)

if(MEETUP_BUILD_TESTS)
    find_package(Qt6 6.5 REQUIRED COMPONENTS Test)
    enable_testing()
    qt_add_executable(meetup_domain_tests
        tests/ValidationLogicTest.cpp
        src/ValidationLogic.h src/ValidationLogic.cpp)
    target_include_directories(meetup_domain_tests PRIVATE src)
    target_link_libraries(meetup_domain_tests PRIVATE Qt6::Test)
    add_test(NAME meetup_domain_tests COMMAND meetup_domain_tests)
endif()
