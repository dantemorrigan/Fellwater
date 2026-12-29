// Run from the project root with @resvg/resvg-js 2.6.2 available to Node.
// Slate reads SVG directly. Canvas only needs these small raster exports.
const fs = require("node:fs");
const { Resvg } = require("@resvg/resvg-js");
const output = "Content/Interface/Canvas";
fs.mkdirSync(output, { recursive: true });

function exportMarks(source, names) {
    for (const name of names) {
        const input = fs.readFileSync(source + "/" + name + ".svg");
        const art = new Resvg(input, { fitTo: { mode: "zoom", value: 2 } });
        fs.writeFileSync(output + "/" + name + ".png", art.render().asPng());
    }
}

exportMarks("Content/Interface", ["Key", "Pad", "Egrets", "Rule"]);
exportMarks("ArtSource/Interface/Canvas", ["Star", "Wake", "Wash", "Shoulder", "Aim", "Mouse", "Stick"]);
