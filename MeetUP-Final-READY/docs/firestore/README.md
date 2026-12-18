# План перехода MeetUP на Cloud Firestore

Этот каталог не влияет на сборку веток `apps-script` и `Final_release` и предназначен для подготовки отдельной ветки `firestore`.

## Зачем переходить

- Google Таблицы + Apps Script удобны для старта, но имеют блокировки `LockService`, медленное построчное удаление/перезапись и привязку к Google Диску.
- Cloud Firestore хранит документы и коллекции напрямую без файла таблицы на Диске.
- В бесплатном тарифе Spark (одна бесплатная база на проект): 1 GiB хранилища, 50 000 чтений документов/день, 20 000 записей/день, 20 000 удалений/день, 10 GiB исходящего трафика/месяц (лимиты сбрасываются около полуночи по тихоокеанскому времени).

## Архитектура без тяжёлого Firebase C++ SDK

Подключать Firebase C++ SDK в Qt 6 (Windows + Android + CMake) избыточно. Вместо этого используется `QNetworkAccessManager` (уже есть в `SheetsSync.cpp`) и Firestore REST API v1:

- Базовый URL: `https://firestore.googleapis.com/v1/projects/<PROJECT_ID>/databases/(default)/documents`
- Чтение одного документа: `GET .../events/<CODE>`
- Частичное обновление без затирания остальных полей: `PATCH .../events/<CODE>/tickets/<QR_HASH>?updateMask.fieldPaths=status&updateMask.fieldPaths=entries&updateMask.fieldPaths=exits&updateMask.fieldPaths=updatedAt`
- Авторизация запросов организатора: заголовок `Authorization: Bearer <FIREBASE_ID_TOKEN>`.

## Схема коллекций (совпадает с `firestore.rules`)

- `events/{code}` — `{ name, venue, startAt, ticketTemplate, ownerUid }` (ключ — 8-значный код мероприятия).
- `events/{code}/tickets/{qrHash}` — `{ guestId, status, entries, exits, updatedAt }`, где `qrHash = SHA-256(qrPayload)`. ФИО и комментарий сюда **не записываются**, поэтому при чтении документа валидатором персональные данные не утекают.
- `events/{code}/guestsPrivate/{guestId}` — `{ fullName, comment, qrHash }` (чтение и запись только владельцу).

## Важно про вход через Google и Яндекс

- В Firebase Authentication Google поддерживается нативно: Google OAuth `id_token` обменивается на Firebase ID Token через Identity Toolkit REST API (`accounts:signInWithIdp`).
- Яндекс ID не является встроенным провайдером Firebase Auth. На бесплатном тарифе Spark (без Cloud Functions для выпуска custom token) для входа через Яндекс в Firestore понадобится либо отдельный бэкенд-сервис для выпуска custom token, либо использование Firebase Auth (Google / Email) на стороне Firestore.

## Порядок работ в ветке `firestore`

1. Создать проект в Firebase Console и включить Cloud Firestore (одна база `(default)`).
2. Опубликовать правила из `docs/firestore/firestore.rules`.
3. Добавить `MEETUP_FIREBASE_PROJECT_ID` и `MEETUP_FIREBASE_API_KEY` в `CMakeLists.txt` и GitHub Secrets.
4. Реализовать класс `FirestoreSync` с тем же QML-интерфейсом, что и `SheetsSync`, сохранив локальную SQLite/SQLCipher.
