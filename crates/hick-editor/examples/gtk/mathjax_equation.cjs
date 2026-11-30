const { mathjax } = require("mathjax-full/js/mathjax.js");
const { TeX } = require("mathjax-full/js/input/tex.js");
const { SVG } = require("mathjax-full/js/output/svg.js");
const { liteAdaptor } = require("mathjax-full/js/adaptors/liteAdaptor.js");
const { RegisterHTMLHandler } = require("mathjax-full/js/handlers/html.js");
require("mathjax-full/js/input/tex/ams/AmsConfiguration.js");

async function main() {
    const mode = process.argv[2];
    if (mode !== "inline" && mode !== "display")
        throw new Error("Expected inline or display mode");
    const chunks = [];
    let inputBytes = 0;
    for await (const chunk of process.stdin) {
        inputBytes += chunk.length;
        if (inputBytes > 16384)
            throw new Error("Equation exceeds input limit");
        chunks.push(chunk);
    }
    const formula = Buffer.concat(chunks).toString("utf8");
    const adaptor = liteAdaptor();
    RegisterHTMLHandler(adaptor);
    const tex = new TeX({
        packages: ["base", "ams"],
        maxBuffer: 16384,
        maxMacros: 1000,
        formatError(_jax, error) { throw error; }
    });
    const document = mathjax.document("", { InputJax: tex, OutputJax: new SVG({ fontCache: "none" }) });
    const svg = adaptor.firstChild(document.convert(formula, {
        display: mode === "display", em: 16, ex: 8
    }));
    if (!svg || adaptor.kind(svg) !== "svg")
        throw new Error("MathJax did not return SVG");
    const width = parseFloat(adaptor.getAttribute(svg, "width")) * 8;
    const height = parseFloat(adaptor.getAttribute(svg, "height")) * 8;
    if (!(width > 0 && height > 0 && Number.isFinite(width) && Number.isFinite(height)))
        throw new Error("MathJax returned invalid dimensions");
    const scale = Math.min(1, 640 / width, 240 / height);
    adaptor.setAttribute(svg, "width", String(Math.max(1, Math.round(width * scale))));
    adaptor.setAttribute(svg, "height", String(Math.max(1, Math.round(height * scale))));
    const output = adaptor.outerHTML(svg);
    if (Buffer.byteLength(output) > 512 * 1024)
        throw new Error("Equation exceeds output limit");
    process.stdout.write(output);
}

main().catch(() => { process.exitCode = 1; });
