// render.js: the page renderer behind Books and arXiv. It runs under
// `mutool run` and keeps one document open, so turning a page doesn't
// reload the file. One command per line on stdin, fields split by tabs:
//   open <path> <w> <h> <em> [css file]  ok <pages> <reflowable> <title> <author>
//   meta <path>                ok <title> <author>  (leaves the open document open)
//   cover <path> <w> <h> <out.pgm>  ok <w> <h>  (the book's cover image, else its first page,
//                              fitted in w x h; leaves the open document open)
//   layout <w> <h> <em>        ok <pages>        (reflowable documents only)
//   bounds <page>              ok <w> <h>        (in points)
//   render <page> <scale> <out.pgm>  ok <w> <h>  (grey, white background)
//   text <page>                ok <the first words on the page>
//   words <page>               w <line> <x0> <y0> <x1> <y1> <word> per word, then ok
//                              (boxes in points; line counts the page's lines from 0)
//   outline                    o <depth> <page> <title> per entry, then ok
// Anything that fails answers err and a message.
// The css file holds the reader's style (font, spacing, margins), added to
// the base below. It is a file because readline keeps only 255 characters
// of a line. MuPDF keeps chapters it has already styled, so a new style
// takes a new open, not a layout.
var BASE_CSS = "body { margin: 0.4em 0 !important; } p { text-align: justify; hyphens: auto; }";

var doc = null;

function clean(s) { return String(s || "").replace(/[\t\r\n]+/g, " ").replace(/^\s+|\s+$/g, ""); }
function out(a) { print(a.join("\t")); }

// The words of a page, split at white space, each with the box round its
// characters. Books picks the word under a finger from these.
function words(page) {
    var line = -1, word = "", box = null, count = 0;
    function flush() {
        if (word && count++ < 1500) out(["w", line, box[0].toFixed(1), box[1].toFixed(1), box[2].toFixed(1), box[3].toFixed(1), word]);
        word = "";
        box = null;
    }
    page.toStructuredText().walk({
        beginLine: function () { flush(); line++; },
        onChar: function (c, origin, font, size, q) {
            if (/\s/.test(c)) { flush(); return; }
            var x0 = Math.min(q[0], q[4]), y0 = Math.min(q[1], q[3]), x1 = Math.max(q[2], q[6]), y1 = Math.max(q[5], q[7]);
            word += c;
            box = box ? [Math.min(box[0], x0), Math.min(box[1], y0), Math.max(box[2], x1), Math.max(box[3], y1)] : [x0, y0, x1, y1];
        },
        endLine: flush
    });
}

// The cover image an EPUB names in its package file: the item marked
// cover-image (EPUB 3), else the one <meta name="cover"> points to (EPUB 2).
// Returns null when it names none, or names a page instead of an image.
function attr(tag, name) {
    var m = new RegExp("\\s" + name + "\\s*=\\s*(\"([^\"]*)\"|'([^']*)')").exec(tag);
    return m ? (m[2] !== undefined ? m[2] : m[3]) : null;
}
function epubCover(path) {
    var a = new Archive(path);
    var opf = /full-path\s*=\s*["']([^"']+)["']/.exec(a.readEntry("META-INF/container.xml").asString());
    if (!opf) return null;
    var pkg = a.readEntry(opf[1]).asString(), tags = pkg.match(/<(opf:)?(item|meta)\b[^>]*>/g) || [];
    var want = null, href = null;
    for (var i = 0; i < tags.length; i++)
        if (/^<(opf:)?meta/.test(tags[i]) && attr(tags[i], "name") === "cover") want = attr(tags[i], "content");
    for (var j = 0; j < tags.length && !href; j++) {
        var t = tags[j];
        if (!/^<(opf:)?item/.test(t) || !/^image\//.test(attr(t, "media-type") || "")) continue;
        if (/(^|\s)cover-image(\s|$)/.test(attr(t, "properties") || "") || (want && attr(t, "id") === want)) href = attr(t, "href");
    }
    if (!href) return null;
    var parts = (opf[1].replace(/[^\/]*$/, "") + decodeURIComponent(href.replace(/[#?].*$/, ""))).split("/"), p = [];
    for (var k = 0; k < parts.length; k++) {
        if (parts[k] === "..") p.pop();
        else if (parts[k] && parts[k] !== ".") p.push(parts[k]);
    }
    return new Image(a.readEntry(p.join("/")));
}

// The cover image of a MOBI: EXTH record 201 counts from the book's first
// image record. Returns null when the book has no cover record.
function mobiCover(path) {
    var b = readFile(path), n = b.getLength();
    function u16(o) { return b.readByte(o) << 8 | b.readByte(o + 1); }
    function u32(o) { return (u16(o) * 65536) + u16(o + 2); }
    if (n < 86 || b.slice(60, 68).asString() !== "BOOKMOBI") return null;
    var recs = u16(76);
    if (!recs || 78 + 8 * recs > n) return null;
    function rec(i) { return i < recs ? u32(78 + 8 * i) : n; }
    var r = rec(0), end = rec(1);
    if (r < 78 + 8 * recs || end > n || end - r < 0x84 ||
        b.slice(r + 16, r + 20).asString() !== "MOBI" || !(u32(r + 0x80) & 0x40)) return null;
    var first = u32(r + 0x6C), x = r + 16 + u32(r + 20);
    if (x + 12 > end || b.slice(x, x + 4).asString() !== "EXTH") return null;
    var exth = u32(x + 4);
    if (exth < 12 || exth > end - x) return null;
    for (var i = 0, p = x + 12, count = u32(x + 8); i < count && p + 8 <= x + exth; i++) {
        var type = u32(p), len = u32(p + 4);
        if (len < 8 || len > x + exth - p) break;
        if (type === 201 && len >= 12) {
            var at = first + u32(p + 8);
            if (at >= recs) return null;
            var a = rec(at), z = rec(at + 1);
            return a >= end && z > a && z <= n ? new Image(b.slice(a, z)) : null;
        }
        p += len;
    }
    return null;
}

// img drawn to fit w x h, grey, saved as a PGM. Returns the size drawn.
function saveFitted(img, w, h, file) {
    var s = Math.min(w / img.getWidth(), h / img.getHeight());
    var pw = Math.max(1, Math.round(img.getWidth() * s)), ph = Math.max(1, Math.round(img.getHeight() * s));
    var pix = new Pixmap(ColorSpace.DeviceGray, [0, 0, pw, ph], false);
    pix.clear(255);
    var dev = new DrawDevice(Matrix.identity, pix);
    dev.fillImage(img, [pw, 0, 0, ph, 0, 0], 1, {});
    dev.close();
    pix.saveAsPNM(file);
    return [pw, ph];
}

function walk(items, depth, list) {
    for (var i = 0; i < items.length; i++) {
        var it = items[i], page = -1;
        try {
            var loc = doc.resolveLink(it.uri);
            page = typeof loc === "number" ? loc : doc.pageNumberFromLocation(loc);
        } catch (e) {}
        list.push(["o", depth, page, clean(it.title)]);
        if (it.down) walk(it.down, depth + 1, list);
    }
}

for (;;) {
    var line = readline();
    if (line === null || line === undefined) break;
    var f = String(line).split("\t");
    try {
        if (f[0] === "open") {
            setUserCSS(BASE_CSS + (f[5] ? readFile(f[5]).asString() : ""), true);
            doc = Document.openDocument(f[1]);
            var reflow = doc.isReflowable();
            if (reflow) doc.layout(+f[2], +f[3], +f[4]);
            out(["ok", doc.countPages(), reflow ? 1 : 0, clean(doc.getMetaData("info:Title")), clean(doc.getMetaData("info:Author"))]);
        } else if (f[0] === "meta") {
            // Opening reads the metadata, but nothing is laid out or drawn.
            var m = Document.openDocument(f[1]);
            out(["ok", clean(m.getMetaData("info:Title")), clean(m.getMetaData("info:Author"))]);
        } else if (f[0] === "cover") {
            // The book's own cover image when it names one. A broken one
            // falls back to the first page.
            var img = null;
            try {
                if (/\.epub$/i.test(f[1])) img = epubCover(f[1]);
                else if (/\.mobi$/i.test(f[1])) img = mobiCover(f[1]);
                if (img) { out(["ok"].concat(saveFitted(img, +f[2], +f[3], f[4]))); continue; }
            } catch (e) {}
            // Reflowable books get a page of 2:3, a cover's shape.
            var c = Document.openDocument(f[1]);
            if (c.isReflowable()) c.layout(600, 900, 22);
            var cp = c.loadPage(0), cb = cp.getBounds();
            var cs = Math.min(+f[2] / (cb[2] - cb[0]), +f[3] / (cb[3] - cb[1]));
            var cpix = cp.toPixmap(Matrix.scale(cs, cs), ColorSpace.DeviceGray, false);
            cpix.saveAsPNM(f[4]);
            out(["ok", cpix.getWidth(), cpix.getHeight()]);
        } else if (f[0] === "layout") {
            doc.layout(+f[1], +f[2], +f[3]);
            out(["ok", doc.countPages()]);
        } else if (f[0] === "bounds") {
            var b = doc.loadPage(+f[1]).getBounds();
            out(["ok", b[2] - b[0], b[3] - b[1]]);
        } else if (f[0] === "render") {
            var s = +f[2];
            var pix = doc.loadPage(+f[1]).toPixmap(Matrix.scale(s, s), ColorSpace.DeviceGray, false);
            pix.saveAsPNM(f[3]);
            out(["ok", pix.getWidth(), pix.getHeight()]);
        } else if (f[0] === "text") {
            var t = clean(doc.loadPage(+f[1]).toStructuredText().asText());
            out(["ok", t.substring(0, 160)]);
        } else if (f[0] === "words") {
            words(doc.loadPage(+f[1]));
            out(["ok"]);
        } else if (f[0] === "outline") {
            var list = [], o = doc.loadOutline();
            if (o) walk(o, 0, list);
            for (var i = 0; i < list.length && i < 400; i++) out(list[i]);
            out(["ok"]);
        } else {
            out(["err", "unknown command"]);
        }
    } catch (e) {
        out(["err", clean(e)]);
    }
}
