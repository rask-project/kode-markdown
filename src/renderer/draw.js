// Kode Markdown's drawing page (src/WebPage.mm): math (MathJax) and Mermaid
// diagrams drawn into PNGs. Evaluated before MathJax and Mermaid.
"use strict";

window.MathJax = {
    tex: {
        // An error fails the drawing: the text stays as written.
        formatError: (jax, error) => {
            throw error;
        },
    },
    svg: { fontCache: "local" },
    startup: { typeset: false },
};

let drawings = 0;

function host() {
    let found = document.getElementById("host");
    if (!found) {
        found = document.createElement("div");
        found.id = "host";
        found.style.position = "absolute";
        found.style.left = "0";
        found.style.top = "0";
        document.body.appendChild(found);
    }
    return found;
}

async function rasterize(svg, width, height, scale) {
    svg.setAttribute("width", width);
    svg.setAttribute("height", height);
    svg.removeAttribute("style");
    const text = new XMLSerializer().serializeToString(svg);
    const image = new Image();
    image.src = "data:image/svg+xml;charset=utf-8," + encodeURIComponent(text);
    await image.decode();
    // At most 8192 pixels a side.
    const pixels = Math.min(scale, 8192 / Math.max(width, height));
    const canvas = document.createElement("canvas");
    canvas.width = Math.ceil(width * pixels);
    canvas.height = Math.ceil(height * pixels);
    const context = canvas.getContext("2d");
    context.scale(pixels, pixels);
    context.drawImage(image, 0, 0, width, height);
    const png = canvas.toDataURL("image/png");
    return { png: png.slice(png.indexOf(",") + 1), width: Math.ceil(width), height: Math.ceil(height) };
}

async function drawMath(code, style) {
    await MathJax.startup.promise;
    const node = MathJax.tex2svg(code, { display: true });
    const place = host();
    place.style.fontSize = style.fontSize + "px";
    place.replaceChildren(node);
    const svg = node.querySelector("svg");
    const box = svg.getBoundingClientRect();
    // Its paths in currentColor.
    svg.setAttribute("color", style.color);
    const drawn = await rasterize(svg, box.width, box.height, style.scale);
    place.replaceChildren();
    return drawn;
}

async function drawDiagram(code, style) {
    mermaid.initialize({
        startOnLoad: false,
        securityLevel: "strict",
        theme: style.dark ? "dark" : "default",
        fontFamily: "-apple-system, 'Helvetica Neue', Helvetica, sans-serif",
        // Labels as SVG text: HTML's (foreignObject) would taint the canvas.
        htmlLabels: false,
        flowchart: { htmlLabels: false },
        class: { htmlLabels: false },
        state: { htmlLabels: false },
    });
    const id = "kode" + ++drawings;
    const place = host();
    try {
        const { svg: text } = await mermaid.render(id, code, place);
        place.innerHTML = text;
        const svg = place.querySelector("svg");
        const view = svg.viewBox.baseVal;
        const box = svg.getBoundingClientRect();
        const width = view && view.width > 0 ? view.width : box.width;
        const height = view && view.height > 0 ? view.height : box.height;
        return await rasterize(svg, width, height, style.scale);
    } finally {
        place.replaceChildren();
        document.getElementById("d" + id)?.remove();
    }
}

window.kodeDraw = async function (kind, code, style) {
    return kind === "math" ? drawMath(code, style) : drawDiagram(code, style);
};
