# MeetUP

Android-приложение на **Qt 6 / C++ / QML** для мероприятий, гостей, QR-билетов и контроля входа/выхода.

## Реализовано

- Создание, редактирование и удаление мероприятий: название, место, дата и время, шаблон билета.
- Автоматический уникальный код мероприятия.
- Гости с ФИО и комментарием; состояние «Внутри» / «Снаружи».
- Свайп карточки гостя влево на полэкрана: редактирование, отправка билета, удаление.
- Подписанный QR каждого гостя и три варианта PNG-билета.
- Отправка билета через системное Android Sharesheet (`ACTION_SEND`, `FileProvider`).
- Счётчики входов, выходов и текущего числа гостей внутри.
- Валидатор с выбором мероприятия и направления:
  - зелёный — вход/выход успешно учтён;
  - оранжевый — повторный вход или попытка выхода гостя, который снаружи;
  - красный — неверная подпись, неизвестный гость или QR другого мероприятия.
- SQLCipher-база с ключом из общей парольной фразы через Argon2id.
- Google OAuth 2.0 + PKCE и синхронизация файла `MeetUP/meetup.sqlite` через Drive API.
- Конфликтная защита: при изменении обеих версий пользователь выбирает локальную или облачную.

## Структура

- `src/Database.cpp` — SQLCipher, схема, CRUD, счётчики и атомарная смена статуса.
- `src/Crypto.cpp` — Argon2id, случайные коды, HMAC-SHA256 для QR.
- `src/DriveSync.cpp` — OAuth, Drive API, контроль версий и конфликтов.
- `src/QrScanner.cpp` — декодирование QR через ZXing.
- `src/QrCodeItem.cpp` — рисование QR через qrcodegen.
- `qml/` — интерфейс и три шаблона билета.
- `android/` — Activity, OAuth deep link, Sharesheet и разрешения.
- `tests/ValidationLogicTest.cpp` — четыре правила переходов входа/выхода.

## Зависимости сборки

- Qt **6.5+**: Quick, QuickControls2, Network, Multimedia, Android kit.
- CMake 3.22+, Ninja, JDK 17, Android SDK/NDK, совместимые с выбранным Qt kit.
- SQLCipher 4.x и OpenSSL, собранные для той же Android ABI.
- Остальные зависимости CMake скачивает сам: qrcodegen 1.8.0, Argon2, ZXing 2.2.1.
- AndroidX Core подключается в `android/build.gradle`.

SQLCipher подключается не через Qt SQL, а напрямую через C API: стандартный Qt SQLite-драйвер не добавляет шифрование. Путь к префиксу SQLCipher задаётся через `SQLCIPHER_ROOT`; ожидаются `include/sqlite3.h` и `lib/libsqlcipher.so` (или платформенный аналог).

### Пример конфигурации

Точные пути зависят от установленного Qt. В Qt Creator выберите Android kit и добавьте параметр CMake:

```text
-DSQLCIPHER_ROOT=C:/deps/android-arm64
```

Пример для командной строки:

```bash
cmake -S . -B build-android -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="<vcpkg>/scripts/buildsystems/vcpkg.cmake" \
  -DVCPKG_TARGET_TRIPLET=arm64-android \
  -DANDROID_ABI=arm64-v8a \
  -DANDROID_PLATFORM=28 \
  -DSQLCIPHER_ROOT="<deps-prefix>" \
  -DQt6_DIR="<Qt>/<version>/android_arm64_v8a/lib/cmake/Qt6"
cmake --build build-android
```

Можно установить SQLCipher и OpenSSL через vcpkg (`sqlcipher:arm64-android`, `openssl:arm64-android`) и передать префикс `vcpkg_installed/arm64-android`. Для статической линковки дополнительные библиотеки указываются в `SQLCIPHER_EXTRA_LIBRARIES`.

## Настройка Google Cloud

1. Создайте проект в Google Cloud Console и включите **Google Drive API**.
2. Настройте OAuth consent screen. Для личного тестирования добавьте свой Google-аккаунт в тестовые пользователи.
3. Создайте OAuth Client ID типа **Desktop app** для native OAuth-потока с PKCE.
4. В MeetUP откройте «Google Drive», вставьте Client ID и Client Secret и войдите. Секрет хранится только в локальных настройках приложения и не встраивается в исходный код.

Для релизной сборки без полей ввода можно передать значения через CMake (они не записываются в исходники):

```text
-DMEETUP_OAUTH_CLIENT_ID=<client-id> -DMEETUP_OAUTH_CLIENT_SECRET=<client-secret>
```

Тогда пользователю нужно только нажать «Войти через Google» и выбрать аккаунт.

Используется scope `drive.file`: приложение видит только созданные им файлы. Для возврата после авторизации `DriveSync` запускает локальный сервер и использует redirect URI `http://127.0.0.1:<свободный порт>/oauth2redirect`.

## Первый запуск и новое устройство

- **Первое устройство:** создайте парольную фразу, добавьте данные, подключите Google и выполните синхронизацию.
- **Новое устройство:** до создания локальной базы откройте «Google Drive / загрузить базу», войдите, скачайте файл и введите ту же парольную фразу.
- Парольная фраза не загружается в Drive и не записывается в настройки. На время работы она хранится в памяти процесса, чтобы безопасно проверить и открыть скачанную базу. Без неё восстановить данные невозможно.

OAuth refresh token хранится в приватных настройках Android-приложения и не попадает в синхронизируемую базу. Для production-версии рекомендуется дополнительно обернуть хранение токена в Android Keystore.

## Шифрование

- При создании файла генерируется 128-битная соль, которую SQLCipher хранит в зарезервированных первых 16 байтах файла.
- Argon2id: 3 итерации, 64 MiB, параллелизм 1; результат — 256-битный ключ.
- SQLCipher получает raw key через `PRAGMA key = "x'…'"`.
- QR содержит UUID гостя и усечённый до 128 бит HMAC-SHA256. Секрет подписи находится внутри зашифрованной базы и синхронизируется вместе с ней.

## Тесты

```bash
cmake -S . -B build-desktop -DMEETUP_BUILD_TESTS=ON -DSQLCIPHER_ROOT="<deps-prefix>"
cmake --build build-desktop --target meetup_domain_tests
ctest --test-dir build-desktop --output-on-failure
```

Тесты не требуют устройства и камеры, но общая конфигурация проекта всё равно требует Qt и SQLCipher.

## Ограничения текущей поставки

Сборка Android APK, установка на устройство, создание базы и её повторное открытие после перезапуска проверены. Для production также нужны релизная подпись, проверка OAuth на реальном keystore и тест синхронизации минимум на двух устройствах.
