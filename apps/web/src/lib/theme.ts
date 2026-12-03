// The UI theme: which of the token sets in styles.css dresses the app.
// A presentation preference, so it persists per browser (localStorage), with
// the operating system’s light/dark preference used when unset or unrecognisable.
//
// Applied as `data-theme` on <html>. An inline script in index.html applies
// the stored value BEFORE the bundle loads, so the first paint is already the
// right theme; this module is the same logic for everything after that
// (initial React mount, and re-application when the settings picker saves).

export type Theme = "dark" | "warm-dark" | "light" | "fern" | "forest";

export const THEME_KEY = "hickory.theme";

export const THEMES: readonly Theme[] = ["dark", "warm-dark", "light", "fern", "forest"];

const isTheme = (value: unknown): value is Theme =>
  value === "dark" || value === "warm-dark" || value === "light" || value === "fern" || value === "forest";

/** Prefer a saved choice; otherwise follow the operating system. */
export function loadTheme(
  storage?: Pick<Storage, "getItem"> | null,
): Theme {
  try {
    const source = storage === undefined
      ? (typeof localStorage === "undefined" ? null : localStorage)
      : storage;
    const stored = source?.getItem(THEME_KEY);
    if (isTheme(stored)) return stored;
  } catch {
    // Storage can be disabled by browser policy; system appearance still works.
  }
  return typeof window !== "undefined" && window.matchMedia?.("(prefers-color-scheme: light)").matches
    ? "light"
    : "dark";
}

export function saveTheme(
  theme: Theme,
  storage: Pick<Storage, "setItem"> | null = typeof localStorage === "undefined" ? null : localStorage,
): void {
  storage?.setItem(THEME_KEY, theme);
}

/**
 * Dress the document in a theme: `data-theme` on the root element selects the
 * token block, and the color-scheme meta keeps whatever the browser paints
 * itself (form controls, scrollbars, the pre-CSS page) on the right side.
 */
export function applyTheme(theme: Theme, doc: Document = document): void {
  doc.documentElement.dataset.theme = theme;
  doc
    .querySelector('meta[name="color-scheme"]')
    ?.setAttribute("content", theme === "light" || theme === "fern" ? "light" : "dark");
}

const watchedDocuments = new WeakSet<Document>();

/** Apply the preference and keep an unsaved default in sync with the OS. */
export function applyStoredTheme(doc: Document = document): Theme {
  const theme = loadTheme();
  applyTheme(theme, doc);
  if (!watchedDocuments.has(doc) && typeof window !== "undefined" && window.matchMedia) {
    const preference = window.matchMedia("(prefers-color-scheme: light)");
    preference.addEventListener("change", () => applyTheme(loadTheme(), doc));
    watchedDocuments.add(doc);
  }
  return theme;
}
export function observeWorkspaceAppearance(onChange: (dark: boolean) => void): () => void {
  const preference = window.matchMedia?.("(prefers-color-scheme: dark)");
  const root = document.documentElement;
  let previous: boolean | undefined;
  const update = () => {
    const mode = root.dataset.appearance;
    const dark = mode === "dark" || (mode !== "light" && (preference?.matches ?? false));
    if (dark === previous) return;
    previous = dark;
    onChange(dark);
  };
  const observer = new MutationObserver(update);
  observer.observe(root, { attributes: true, attributeFilter: ["data-appearance"] });
  preference?.addEventListener("change", update);
  update();
  return () => {
    observer.disconnect();
    preference?.removeEventListener("change", update);
  };
}
