const HEADERS = {
  Events: ["id", "code", "name", "venue", "startAt", "ticketTemplate", "ownerHash"],
  Guests: ["id", "eventId", "fullName", "comment", "status", "entries", "exits", "qr"],
  ScanRequests: ["requestId", "code", "guestId", "direction", "payload", "kind", "title", "message"]
};

function getSpreadsheet() {
  const id = PropertiesService.getScriptProperties().getProperty("SPREADSHEET_ID");
  if (id) return SpreadsheetApp.openById(id);
  const created = SpreadsheetApp.create("MeetUP_DB");
  PropertiesService.getScriptProperties().setProperty("SPREADSHEET_ID", created.getId());
  return created;
}

function getSheet(name) {
  const spreadsheet = getSpreadsheet();
  const sheet = spreadsheet.getSheetByName(name) || spreadsheet.insertSheet(name);
  if (sheet.getLastRow() === 0) sheet.appendRow(HEADERS[name]);
  return sheet;
}

const CODE_ALPHABET = "23456789ABCDEFGHJKMNPQRSTUVWXYZ";
const CODE_PATTERN = /^[23456789ABCDEFGHJKMNPQRSTUVWXYZ]{8}$/;
const UUID_PATTERN = /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/i;

function hashToken(token) {
  return Utilities.computeDigest(Utilities.DigestAlgorithm.SHA_256, token, Utilities.Charset.UTF_8)
    .map(byte => ("0" + (byte & 255).toString(16)).slice(-2)).join("");
}

function generateCode(events) {
  const used = new Set(events.slice(1).map(row => String(row[1])));
  for (let attempt = 0; attempt < 100; ++attempt) {
    let code = "";
    for (let i = 0; i < 8; ++i) code += CODE_ALPHABET[Math.floor(Math.random() * CODE_ALPHABET.length)];
    if (!used.has(code)) return code;
  }
  throw new Error("Не удалось выделить уникальный код.");
}

function findEvent(events, code) {
  const normalized = String(code || "").trim().toUpperCase();
  for (let i = 1; i < events.length; ++i) {
    if (String(events[i][1]).trim().toUpperCase() === normalized) return { row: i + 1, values: events[i] };
  }
  return null;
}

function cleanEvent(input) {
  if (!input || typeof input.id !== "string" || !UUID_PATTERN.test(input.id)) throw new Error("Некорректный UUID мероприятия.");
  if (typeof input.name !== "string" || !input.name.trim() || input.name.length > 120) throw new Error("Некорректное название.");
  if (typeof input.venue !== "string" || input.venue.length > 180) throw new Error("Некорректное место.");
  if (typeof input.startAt !== "string" || input.startAt.length > 40) throw new Error("Некорректное время.");
  if (!Array.isArray(input.guests) || input.guests.length > 10000) throw new Error("Некорректный список гостей.");
  for (const guest of input.guests) {
    if (!guest || typeof guest.id !== "string" || !UUID_PATTERN.test(guest.id)) throw new Error("Некорректный UUID гостя.");
    if (typeof guest.fullName !== "string" || guest.fullName.length > 180) throw new Error("Некорректное ФИО.");
    if (typeof guest.comment !== "string" || guest.comment.length > 2000) throw new Error("Слишком длинный комментарий.");
  }
}

function upsertEvents(input) {
  if (typeof input.ownerToken !== "string" || !/^[0-9a-f]{64}$/i.test(input.ownerToken)) throw new Error("Некорректный ключ организатора.");
  if (!Array.isArray(input.events) || input.events.length > 500) throw new Error("Некорректный список мероприятий.");
  const lock = LockService.getScriptLock();
  lock.waitLock(10000);
  try {
    const ownerHash = hashToken(input.ownerToken);
    const eventsSh = getSheet("Events");
    const guestsSh = getSheet("Guests");
    const events = eventsSh.getDataRange().getValues();
    const codes = [];
    const guestStats = [];
    const existingGuestsRows = guestsSh.getDataRange().getValues();
    const existingByGuestId = {};
    for (let i = 1; i < existingGuestsRows.length; ++i) {
      const r = existingGuestsRows[i];
      existingByGuestId[String(r[0])] = {
        status: Number(r[4]) === 1 ? 1 : 0,
        entries: Number(r[5]) || 0,
        exits: Number(r[6]) || 0
      };
    }

    for (const inputEvent of input.events) {
      cleanEvent(inputEvent);
      const found = events.find(row => String(row[0]) === inputEvent.id);
      let row = found ? events.indexOf(found) + 1 : 0;
      let code = found ? String(found[1]) : "";
      if (found && String(found[6]) !== ownerHash) throw new Error("Недостаточно прав для изменения мероприятия.");
      if (!CODE_PATTERN.test(code)) code = generateCode(events);
      if (!found) {
        eventsSh.appendRow([inputEvent.id, code, inputEvent.name.trim(), inputEvent.venue.trim(), inputEvent.startAt,
          Number(inputEvent.ticketTemplate) || 0, ownerHash]);
        row = eventsSh.getLastRow();
      } else {
        eventsSh.getRange(row, 2, 1, 6).setValues([[
          code, inputEvent.name.trim(), inputEvent.venue.trim(), inputEvent.startAt,
          Number(inputEvent.ticketTemplate) || 0, ownerHash
        ]]);
      }
      codes.push({ id: inputEvent.id, code });
      for (let i = guestsSh.getLastRow(); i > 1; --i) {
        if (String(guestsSh.getRange(i, 2).getValue()) === inputEvent.id) guestsSh.deleteRow(i);
      }
      inputEvent.guests.forEach(guest => {
        let status = Number(guest.status) === 1 ? 1 : 0;
        let entries = Number(guest.entries) || 0;
        let exits = Number(guest.exits) || 0;
        const remote = existingByGuestId[String(guest.id)];
        if (remote && (remote.entries + remote.exits) > (entries + exits)) {
          status = remote.status;
          entries = remote.entries;
          exits = remote.exits;
        }
        guestsSh.appendRow([
          guest.id, inputEvent.id, guest.fullName, guest.comment,
          status, entries, exits, guest.qr
        ]);
        guestStats.push({ id: guest.id, status, entries, exits });
      });
    }
    return { ok: true, codes, guestStats };
  } finally {
    lock.releaseLock();
  }
}

function getPublicEvent(input) {
  const events = getSheet("Events").getDataRange().getValues();
  const code = String(input.code || input.uuid || "").trim().toUpperCase();
  const found = findEvent(events, code);
  if (!found) return { ok: false, error: "Мероприятие с таким кодом не найдено." };
  return { ok: true, event: {
    code: found.values[1], name: found.values[2], venue: found.values[3], startAt: found.values[4]
  }};
}

function getOrganizerStats(input) {
  if (typeof input.ownerToken !== "string" || !/^[0-9a-f]{64}$/i.test(input.ownerToken)) throw new Error("Некорректный ключ организатора.");
  const ownerHash = hashToken(input.ownerToken);
  const events = getSheet("Events").getDataRange().getValues();
  const allowed = new Set();
  for (let i = 1; i < events.length; ++i) {
    if (String(events[i][6]) === ownerHash) allowed.add(String(events[i][0]));
  }
  const guests = getSheet("Guests").getDataRange().getValues();
  const result = [];
  for (let i = 1; i < guests.length; ++i) {
    if (!allowed.has(String(guests[i][1]))) continue;
    result.push({
      id: String(guests[i][0]),
      status: Number(guests[i][4]) || 0,
      entries: Number(guests[i][5]) || 0,
      exits: Number(guests[i][6]) || 0
    });
  }
  return { ok: true, guests: result };
}

function validationResult(kind, title, message) {
  return { kind, title, message };
}

function validateQr(input) {
  const lock = LockService.getScriptLock();
  lock.waitLock(10000);
  try {
    const events = getSheet("Events").getDataRange().getValues();
    const guestsSh = getSheet("Guests");
    const requestsSh = getSheet("ScanRequests");
    const code = String(input.code || input.uuid || "").trim().toUpperCase();
    const direction = input.exitMode ? "exit" : "enter";
    const requestId = String(input.requestId || "");
    if (requestId) {
      const requests = requestsSh.getDataRange().getValues();
      for (let i = 1; i < requests.length; ++i) {
        if (String(requests[i][0]) === requestId) {
          if (String(requests[i][1]) !== code || String(requests[i][3]) !== direction || String(requests[i][4]) !== String(input.payload)) {
            throw new Error("Конфликт идентификатора запроса.");
          }
          return validationResult(requests[i][5], requests[i][6], requests[i][7]);
        }
      }
    }
    const found = findEvent(events, code);
    if (!found) return validationResult("red", "Мероприятие не найдено", "");
    const eventId = String(found.values[0]);
    const guests = guestsSh.getDataRange().getValues();
    for (let i = 1; i < guests.length; ++i) {
      if (String(guests[i][1]) !== eventId || String(guests[i][7]) !== String(input.payload)) continue;
      const status = Number(guests[i][4]);
      const entries = Number(guests[i][5]) || 0;
      const exits = Number(guests[i][6]) || 0;
      let result;
      if (!input.exitMode && status === 0) {
        guestsSh.getRange(i + 1, 5, 1, 2).setValues([[1, entries + 1]]);
        result = validationResult("green", "Вход разрешён", "Гость отмечен внутри");
      } else if (input.exitMode && status === 1) {
        guestsSh.getRange(i + 1, 5).setValue(0);
        guestsSh.getRange(i + 1, 7).setValue(exits + 1);
        result = validationResult("green", "Выход отмечен", "Гость отмечен снаружи");
      } else {
        result = validationResult("orange", input.exitMode ? "Гость ещё не вошёл" : "Гость уже внутри", "Повторное сканирование не учтено");
      }
      if (requestId) requestsSh.appendRow([requestId, code, guests[i][0], direction, String(input.payload), result.kind, result.title, result.message]);
      return result;
    }
    return validationResult("red", "Недействительный QR", "Билет не найден");
  } finally {
    lock.releaseLock();
  }
}

function getOwnerStats(input) {
  if (typeof input.ownerToken !== "string" || !/^[0-9a-f]{64}$/i.test(input.ownerToken)) {
    throw new Error("Некорректный ключ организатора.");
  }
  const ownerHash = hashToken(input.ownerToken);
  const events = getSheet("Events").getDataRange().getValues();
  const ownedEventIds = new Set();
  for (let i = 1; i < events.length; ++i) {
    if (String(events[i][6]) === ownerHash) ownedEventIds.add(String(events[i][0]));
  }
  const guests = getSheet("Guests").getDataRange().getValues();
  const guestStats = [];
  for (let i = 1; i < guests.length; ++i) {
    if (!ownedEventIds.has(String(guests[i][1]))) continue;
    guestStats.push({
      id: String(guests[i][0]),
      status: Number(guests[i][4]) === 1 ? 1 : 0,
      entries: Number(guests[i][5]) || 0,
      exits: Number(guests[i][6]) || 0
    });
  }
  return { ok: true, guestStats };
}

function doPost(e) {
  try {
    const input = JSON.parse(e.postData.contents);
    let result;
    if (input.action === "upsertEvents") result = upsertEvents(input);
    else if (input.action === "getOwnerStats") result = getOwnerStats(input);
    else if (input.action === "getPublicEvent") result = getPublicEvent(input);
    else if (input.action === "getOrganizerStats") result = getOrganizerStats(input);
    else if (input.action === "validateQr") result = validateQr(input);
    else result = { ok: false, error: "Unknown action" };
    return ContentService.createTextOutput(JSON.stringify(result)).setMimeType(ContentService.MimeType.JSON);
  } catch (error) {
    return ContentService.createTextOutput(JSON.stringify({ ok: false, error: String(error.message || error) })).setMimeType(ContentService.MimeType.JSON);
  }
}

