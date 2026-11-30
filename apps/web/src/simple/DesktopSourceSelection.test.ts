import { expect, it } from "vitest";
import { applyDesktopSelection } from "./DesktopSourceSelection";

function setup() {
  let publications = 0;
  const target = { text: "a🐝\r\nb", caretOffset: 0, readonly: true, dirty: false,
    publish() { publications++; } };
  return { target, current: { source: target.text, revision: 7 }, publications: () => publications };
}

it("publishes a native caret without editing source, dirty state or readonly permission", () => {
  const { target, current, publications } = setup();
  expect(applyDesktopSelection(target, current, { revision: 7, anchor: 1, caret: 5 })).toBe(true);
  expect(target).toMatchObject({ text: "a🐝\r\nb", caretOffset: 5, readonly: true, dirty: false });
  expect(publications()).toBe(1);
  expect(applyDesktopSelection(target, current, { revision: 7, anchor: 3, caret: 5 })).toBe(true);
  expect(publications()).toBe(1);
});

it("rejects an old revision even when source bytes agree, and a changed current source", () => {
  const { target, current, publications } = setup();
  expect(applyDesktopSelection(target, current, { revision: 6, anchor: 0, caret: 5 })).toBe(false);
  target.text += "!";
  expect(applyDesktopSelection(target, current, { revision: 7, anchor: 0, caret: 5 })).toBe(false);
  expect(target.caretOffset).toBe(0);
  expect(publications()).toBe(0);
});

it.each([-1, 2, 4, 7, 1.5, NaN, Infinity])("rejects invalid or split UTF-16/CRLF endpoint %s", offset => {
  const { target, current, publications } = setup();
  for (const [anchor, caret] of [[0, offset], [offset, 5]]) {
    expect(applyDesktopSelection(target, current, { revision: 7, anchor, caret })).toBe(false);
  }
  expect(target.caretOffset).toBe(0);
  expect(publications()).toBe(0);
});

