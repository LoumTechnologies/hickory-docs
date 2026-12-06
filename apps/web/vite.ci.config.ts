import { defineConfig } from "vite";
import react from "@vitejs/plugin-react";
import { resolve } from "node:path";

export default defineConfig(({ mode }) => {
  const portable = mode === "portable";
  return {
    plugins: [react()],
    base: "./",
    publicDir: false,
    build: {
      outDir: "dist-ci",
      assetsInlineLimit: portable ? Number.MAX_SAFE_INTEGER : undefined,
      modulePreload: !portable,
      cssCodeSplit: !portable,
      rollupOptions: {
        input: resolve(import.meta.dirname, "ci.html"),
        output: { inlineDynamicImports: portable },
      },
    },
  };
});
