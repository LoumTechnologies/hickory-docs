export function applyDesktopSelection(
  target: { text: string; caretOffset: number; publish(): void },
  current: { source: string; revision: number },
  observed: { revision: number; anchor: number; caret: number },
): boolean {
  if (!Number.isSafeInteger(current.revision) || current.revision < 0 || observed.revision !== current.revision
    || target.text !== current.source) return false;
  const boundary = (offset: number) => {
    if (!Number.isSafeInteger(offset) || offset < 0 || offset > current.source.length) return false;
    const left = current.source.charCodeAt(offset - 1), right = current.source.charCodeAt(offset);
    return !(left === 13 && right === 10)
      && !(left >= 0xd800 && left <= 0xdbff && right >= 0xdc00 && right <= 0xdfff);
  };
  if (!boundary(observed.anchor) || !boundary(observed.caret)) return false;
  if (target.caretOffset !== observed.caret) {
    target.caretOffset = observed.caret;
    target.publish();
  }
  return true;
}

