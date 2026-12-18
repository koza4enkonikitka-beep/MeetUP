const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const crypto = require('node:crypto');

const values = {
  Events: [['id', 'code', 'name', 'venue', 'startAt', 'ticketTemplate', 'ownerHash']],
  Guests: [['id', 'eventId', 'fullName', 'comment', 'status', 'entries', 'exits', 'qr']],
  ScanRequests: [['requestId', 'code', 'guestId', 'direction', 'payload', 'kind', 'title', 'message']]
};
const sheets = {};

function sheet(name) {
  if (!sheets[name]) {
    const rows = values[name];
    sheets[name] = {
      clearContents() { rows.length = 0; },
      appendRow(row) { rows.push(row.slice()); },
      getLastRow() { return rows.length; },
      getDataRange() { return { getValues: () => rows.map(row => row.slice()) }; },
      deleteRow(row) { rows.splice(row - 1, 1); },
      getRange(row, col, rowCount = 1, colCount = 1) {
        return {
          getValue() { return rows[row - 1][col - 1]; },
          setValues(input) {
            for (let r = 0; r < rowCount; ++r) for (let c = 0; c < colCount; ++c) rows[row - 1 + r][col - 1 + c] = input[r][c];
          },
          setValue(value) { rows[row - 1][col - 1] = value; }
        };
      }
    };
  }
  return sheets[name];
}

const properties = {};
const spreadsheet = {
  getSheetByName(name) { return sheets[name] || null; },
  insertSheet: sheet,
  getId() { return 'test-spreadsheet'; }
};

const context = {
  SpreadsheetApp: {
    openById(id) { assert.equal(id, 'test-spreadsheet'); return spreadsheet; },
    create() { return spreadsheet; }
  },
  PropertiesService: {
    getScriptProperties: () => ({
      getProperty(key) { return properties[key] || null; },
      setProperty(key, value) { properties[key] = value; }
    })
  },
  ContentService: { MimeType: { JSON: 'json' }, createTextOutput(text) { return { body: text, setMimeType() { return this; } }; } },
  LockService: { getScriptLock: () => ({ waitLock() {}, releaseLock() {} }) },
  Utilities: {
    Charset: { UTF_8: 'utf8' },
    DigestAlgorithm: { SHA_256: 'sha256' },
    computeDigest(algorithm, token) {
      return [...crypto.createHash('sha256').update(token, 'utf8').digest()].map(x => x > 127 ? x - 256 : x);
    }
  }
};
vm.createContext(context);
vm.runInContext(fs.readFileSync(`${__dirname}/Code.gs`, 'utf8'), context);
const post = body => JSON.parse(context.doPost({ postData: { contents: JSON.stringify(body) } }).body);

const id1 = '550e8400-e29b-41d4-a716-446655440000';
const id2 = 'f51d00af-9283-4db1-8166-c0c96f3dbae6';
const guest1 = { id: '870efb86-36c5-4e31-b7a4-174d9b95a2ac', fullName: 'Guest', comment: '', status: 0, entries: 0, exits: 0, qr: 'MUP1.test' };
const guest2 = { id: 'a51d00af-9283-4db1-8166-c0c96f3dbae6', fullName: 'Other', comment: '', status: 0, entries: 0, exits: 0, qr: 'MUP1.other' };

test('global events, public lookup, ownership and QR transitions work', () => {
  const first = post({ action: 'upsertEvents', ownerToken: 'a'.repeat(64), events: [{ id: id1, name: 'Party', venue: 'Hall', startAt: '16.12.2026 20:00', ticketTemplate: 0, guests: [guest1] }] });
  assert.equal(first.ok, true);
  const code1 = first.codes[0].code;
  assert.match(code1, /^[23456789ABCDEFGHJKMNPQRSTUVWXYZ]{8}$/);

  const pub = post({ action: 'getPublicEvent', code: code1 });
  assert.equal(pub.ok, true);
  assert.equal(pub.event.name, 'Party');
  assert.equal('guests' in pub, false);

  const request = { action: 'validateQr', code: code1, payload: 'MUP1.test', exitMode: false, requestId: id2 };
  assert.equal(post(request).kind, 'green');
  assert.equal(post(request).kind, 'green');
  assert.equal(values.Guests[1][5], 1);
  const stats = post({ action: 'getOrganizerStats', ownerToken: 'a'.repeat(64) });
  assert.equal(stats.ok, true);
  assert.equal(stats.guests[0].status, 1);
  assert.equal(post({ action: 'validateQr', code: code1, payload: 'MUP1.test', exitMode: false, requestId: crypto.randomUUID() }).kind, 'orange');

  const otherOwner = post({ action: 'upsertEvents', ownerToken: 'b'.repeat(64), events: [{ id: id1, name: 'Hacked', venue: 'Hall', startAt: '16.12.2026 20:00', guests: [] }] });
  assert.equal(otherOwner.ok, false);

  const second = post({ action: 'upsertEvents', ownerToken: 'b'.repeat(64), events: [{ id: id2, name: 'Other', venue: 'Club', startAt: '17.12.2026 20:00', guests: [guest2] }] });
  assert.equal(second.ok, true);
  assert.notEqual(second.codes[0].code, code1);
  assert.equal(post({ action: 'validateQr', code: code1, payload: 'MUP1.test', exitMode: true, requestId: crypto.randomUUID() }).kind, 'green');
  assert.equal(values.Guests[1][4], 0);
  assert.equal(values.Guests[1][6], 1);
});
