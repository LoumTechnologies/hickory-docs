<h:doc xmlns:h="http://www.hickorydocs.com/1.0">
# The corner shop's architecture

Receipts read prices from the catalog. Keep that dependency one-way so the
catalog can supply prices without knowing how receipts are calculated. The
TypeScript compiler resolves each reference. An arrow points from the
component that uses a declaration to the component that defines it.

Open the diagram in Hickory Docs, then use **Show diagram source** to see the
GraphQL query and graph builder. Each box opens a source file for its component.

<h:copy id="shop-topology">
{"nodes":["shop/catalog.ts","shop/receipt.ts"],"edges":[["shop/receipt.ts","shop/catalog.ts"]]}
</h:copy>

<h:diagram renderer="code-model" verify-topology="#shop-topology">
function codeModelQuery() {
  return {
    language: "typescript",
    query: `{
      sourceIndex {
        files { path occurrences { symbols unresolved } }
        symbols { id declarations { file } }
      }
    }`,
  };
}

function buildDiagram({ sourceIndex }) {
  const files = sourceIndex.files.filter(({ path }) => /^shop\/.+\.ts$/.test(path));
  // A module and its same-named folder belong to one component.
  const componentByFile = new Map(files.map(({ path }) => [
    path, path.replace(/^(shop\/[^/]+)\/.+$/, "$1.ts"),
  ]));
  const declarations = new Map(sourceIndex.symbols.map(symbol => [symbol.id, symbol.declarations]));

  const components = new Map();
  for (const { path } of files) {
    const id = componentByFile.get(path);
    // Prefer the top-level module as the link when the component has one.
    if (!components.has(id) || id === path) {
      components.set(id, {
        id,
        label: id.split("/").pop().replace(/\.ts$/, ""),
        href: path.split("/").map(encodeURIComponent).join("/") + "#L1",
      });
    }
  }

  // Draw one arrow per component pair. Imports and uses can resolve to the
  // same declaration, and references inside a component stay inside its box.
  const edges = new Map();
  for (const file of files) {
    const from = componentByFile.get(file.path);
    for (const occurrence of file.occurrences) {
      if (occurrence.unresolved) continue;
      for (const symbol of occurrence.symbols) {
        for (const declaration of declarations.get(symbol) ?? []) {
          const to = componentByFile.get(declaration.file);
          if (to && to !== from) {
            edges.set(JSON.stringify([from, to]), { from, to });
          }
        }
      }
    }
  }
  const nodes = Array.from(components.values());
  return { topology: { nodes, edges: Array.from(edges.values()) } };
}
</h:diagram>

## See the check fail

With `hick-model-typescript` installed on your PATH, run this from the folder
containing this file. CI can run the same command without opening an editor.

```sh
hick test architecture.md
```

For a development checkout or a downloaded archive, you can install the
included provider from the repository or archive root with Node.js and npm.
Use an absolute location outside the checkout so the verifier trusts the
provider as an installed tool.

```sh
provider_dir=$(mktemp -d)
cp code-models/typescript/{hick-model-typescript,*.js,package*.json} "$provider_dir/"
npm --prefix "$provider_dir" ci
export PATH="$provider_dir:$PATH"
```

Now add this to `shop/catalog.ts` and save it.

```ts
import { receiptTotalCents } from "./receipt";

export function sampleReceiptCents(): number {
  return receiptTotalCents(2);
}
```

The live diagram gains a **catalog → receipt** arrow. Run the test again. It
exits with code 3 and names the added relationship. Remove the new import and
function to restore the approved architecture. If you intend to allow the
dependency, review the graph and replace the JSON in the source fragment
named `shop-topology` with the candidate printed by the test. Run it again to
confirm your approval and commit the source change with the code.

## Choose what counts as an architectural change

Changing a price leaves the diagram's topology intact. You can also move
pricing code into `shop/catalog/prices.ts` and have `catalog.ts` re-export
it. The graph builder puts both files in the same component, so the new
internal reference leaves the approval intact. The query chooses which
compiler facts to read. The graph builder chooses which relationships are
significant enough to review.

</h:doc>
