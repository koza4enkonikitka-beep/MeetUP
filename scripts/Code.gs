const ADMIN_KEY = "MEETUP-ADMIN-2026";

function doPost(e) {
  const req = JSON.parse(e.postData.contents);
  const ss = SpreadsheetApp.getActiveSpreadsheet();
  const eventsSh = ss.getSheetByName("Events") || ss.insertSheet("Events");
  const guestsSh = ss.getSheetByName("Guests") || ss.insertSheet("Guests");

  if (req.action === "getPublicEvent") {
    const rows = eventsSh.getDataRange().getValues();
    for (let i = 1; i < rows.length; i++) {
      if (String(rows[i][1]) === String(req.uuid)) {
        return out({
          ok: true,
          event: { code: rows[i][1], name: rows[i][2], venue: rows[i][3], startAt: rows[i][4] }
        });
      }
    }
    return out({ ok: false, error: "Мероприятие с таким UUID не найдено" });
  }

  if (req.action === "validateQr") {
    const evRows = eventsSh.getDataRange().getValues();
    let eventId = "";
    for (let i = 1; i < evRows.length; i++) {
      if (String(evRows[i][1]) === String(req.uuid)) { eventId = String(evRows[i][0]); break; }
    }
    if (!eventId) return out({ kind: "red", title: "Мероприятие не найдено", message: "" });

    const gRows = guestsSh.getDataRange().getValues();
    for (let i = 1; i < gRows.length; i++) {
      if (String(gRows[i][1]) === eventId && String(gRows[i][7]) === String(req.payload)) {
        const status = Number(gRows[i][4]);
        const exitMode = Boolean(req.exitMode);
        if (!exitMode && status === 0) {
          guestsSh.getRange(i + 1, 5, 1, 2).setValues([[1, Number(gRows[i][5]) + 1]]);
          return out({ kind: "green", title: "Вход разрешён", message: "Гость отмечен внутри" });
        }
        if (exitMode && status === 1) {
          guestsSh.getRange(i + 1, 5).setValue(0);
          guestsSh.getRange(i + 1, 7).setValue(Number(gRows[i][6]) + 1);
          return out({ kind: "green", title: "Выход отмечен", message: "Гость отмечен снаружи" });
        }
        return out({
          kind: "orange",
          title: exitMode ? "Гость ещё не вошёл" : "Гость уже внутри",
          message: "Повторное сканирование не учтено"
        });
      }
    }
    return out({ kind: "red", title: "Недействительный QR", message: "Билет не найден" });
  }

  if (req.adminKey !== ADMIN_KEY) return out({ ok: false, error: "Неверный ключ создателя" });

  if (req.action === "pushAll") {
    eventsSh.clearContents();
    eventsSh.appendRow(["id", "code_uuid", "name", "venue", "startAt", "ticketTemplate"]);
    (req.events || []).forEach(ev =>
      eventsSh.appendRow([ev.id, ev.code, ev.name, ev.venue, ev.startAt, ev.ticketTemplate]));

    guestsSh.clearContents();
    guestsSh.appendRow(["id", "eventId", "fullName", "comment", "status", "entries", "exits", "qr"]);
    (req.guests || []).forEach(g =>
      guestsSh.appendRow([g.id, g.eventId, g.fullName, g.comment, g.status, g.entries, g.exits, g.qr]));
    return out({ ok: true });
  }

  return out({ ok: false, error: "Unknown action" });
}

function out(obj) {
  return ContentService.createTextOutput(JSON.stringify(obj)).setMimeType(ContentService.MimeType.JSON);
}
