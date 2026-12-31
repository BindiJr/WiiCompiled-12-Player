// node scripts/proof-hud-typeface.cjs [text] [cap pixels] > proof.svg
// Read the public data directly. No installed typeface or drawing package needed.
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const header = fs.readFileSync(path.join(__dirname,
    '../runtime/src/hle/eight_view/hud_typeface.h'), 'utf8');
const outlines = new Map(), glyphs = new Map(), pairs = new Map();

for (const [, id, body] of header.matchAll(/Command (\w+)\[\] = \{([^;]+)\};/g)) {
    const commands = [];
    const code = String.fromCharCode(Number(id.slice(4)));
    const [base, mark] = code.normalize('NFD');
    const holes = 'B8&Øøæœ'.includes(base) ? 2 : 'ADOPQR0469abdegopqÆŒ'.includes(base) ? 1 : 0;
    const detached = 'ij!?:'.includes(code) ? 1 : 0;
    // Accented i replaces the dot. The ring has a counter of its own.
    const pieces = !mark || mark === '\u0327' ? 0 : mark === '\u0308' || mark === '\u030a' ? 2 : 1;
    let open = false, start, x, y, area, contours = 0;
    for (const line of body.trim().split('\n')) {
        const [, op, args] = line.trim().match(/^\{'([MLQZ])'([,\d -]*)\},$/);
        const v = args.split(',').slice(1).map(Number);
        assert(v.every(n => Number.isInteger(n) && n >= -32768 && n <= 32767));
        assert.equal(v.length, { M: 2, L: 2, Q: 4, Z: 0 }[op]);
        assert.equal(open, op !== 'M', id + ' has an unclosed or missing contour');
        commands.push(op + v.join(' '));
        if (op === 'M') {
            open = true;
            start = v;
            [x, y] = v;
            area = 0;
            continue;
        }
        const [u, w] = op === 'Z' ? start : v.slice(-2);
        const cross = x * w - y * u;
        // Three times the integral of x dy - y dx, including curved segments.
        area += op === 'Q' ? cross + 2 * (x*v[1] - y*v[0] + v[0]*w - v[1]*u) : 3*cross;
        x = u;
        y = w;
        if (op === 'Z') {
            const hole = (contours > 0 && contours <= holes) ||
                (mark === '\u030a' && contours === holes + 2);
            assert(hole ? area < 0 : area > 0, id + ' has invalid winding');
            contours++;
            open = false;
        }
    }
    assert(!open);
    assert.equal(contours, 1 + holes + detached + pieces, id);
    outlines.set(id, commands.join(' '));
}
for (const [, encoded, width, id] of header.matchAll(/\{u?'(\\u[0-9A-F]{4}|\\'|.)', (\d+), (\w+), (?:sizeof\(|0\})/g)) {
    const c = encoded.startsWith('\\u') ? String.fromCharCode(parseInt(encoded.slice(2), 16)) : encoded.slice(-1);
    if (id === 'nullptr') {
        assert.equal(c, ' ');
        glyphs.set(c, { advance: Number(width), d: '' });
        continue;
    }
    assert.equal(id, 'ink_' + c.charCodeAt(0));
    assert(outlines.has(id) && !glyphs.has(c) && Number(width) > 0);
    glyphs.set(c, { advance: Number(width), d: outlines.get(id) });
}
assert.equal(glyphs.size, outlines.size + 1);
const latin = 'ÀÁÂÃÄÅÆÇÈÉÊËÌÍÎÏÑÒÓÔÕÖØÙÚÛÜÝßàáâãäåæçèéêëìíîïñòóôõöøùúûüýÿŒœŸ';
const repertoire = latin + "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 .,'-&!?:/+()";
assert.equal(glyphs.size, repertoire.length);
for (const c of repertoire) assert(glyphs.has(c));
for (const [, a, b, adjustment] of header.matchAll(/\{'(.)', '(.)', (-?\d+)\}/g)) {
    assert(glyphs.has(a) && glyphs.has(b) && !pairs.has(a+b));
    pairs.set(a+b, Number(adjustment));
}

for (const pair of ['st', 'nd', 'rd', 'th']) assert(pairs.has(pair));

function draw(text, cap) {
    assert(Number.isFinite(cap) && cap > 0);
    let x = 0, prev = '', paths = '';
    for (const c of text.normalize('NFC')) {
        const g = glyphs.get(c);
        assert(g, 'Unknown letter ' + c);
        x += pairs.get(prev+c) || 0;
        if (g.d) paths += '<path transform="translate(' + x + ' 0)" d="' + g.d + '"/>\n';
        x += g.advance;
        prev = c;
    }
    const width = Math.ceil((x+300)*cap/1000), height = Math.ceil(1860*cap/1000);
    return '<svg xmlns="http://www.w3.org/2000/svg" width="' + width + '" height="' + height +
        '">\n<rect width="100%" height="100%" fill="black"/>\n<g fill="white" transform="scale(' +
        cap/1000 + ') translate(150 1430)">\n' + paths + '</g>\n</svg>\n';
}
if (require.main === module) {
    for (const c of latin) {
        assert.equal(draw(c, 18), draw(c.normalize('NFD'), 18));
        const [base, mark] = c.normalize('NFD');
        if (mark && mark !== '\u0327') {
            const body = glyphs.get(base).d;
            const stem = base === 'i' ? body.slice(body.indexOf('Z') + 2) : body;
            assert(glyphs.get(c).d.startsWith(stem), c + ' has an unexpected base');
        }
    }
    const sample = 'José  Muñoz  Anaïs  João  François  Åsa  Søren  Zoë  Straße';
    process.stdout.write(draw(process.argv[2] || sample, Number(process.argv[3] || 240)));
}
module.exports = { glyphs, pairs, draw };
