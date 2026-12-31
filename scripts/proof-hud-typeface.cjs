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
    let open = false, start, x, y, area, contours = 0;
    for (const line of body.trim().split('\n')) {
        const [, op, args] = line.trim().match(/^\{'([MLQZ])'([,\d -]*)\},$/);
        const v = args.split(',').slice(1).map(Number);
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
            // The only enclosed space in this set is the second contour of d.
            const hole = id === 'd' && contours === 1;
            assert(hole ? area < 0 : area > 0, id + ' has invalid winding');
            contours++;
            open = false;
        }
    }
    assert(!open);
    assert.equal(contours, id === 'd' ? 2 : 1);
    outlines.set(id, commands.join(' '));
}
for (const [, c, width, id] of header.matchAll(/\{'(.)', (\d+), (\w+), sizeof\(/g)) {
    assert(outlines.has(id) && !glyphs.has(c) && Number(width) > 0);
    glyphs.set(c, { advance: Number(width), d: outlines.get(id) });
}
assert.equal(glyphs.size, outlines.size);
for (const c of 'stndrh') assert(glyphs.has(c));
for (const [, a, b, adjustment] of header.matchAll(/\{'(.)', '(.)', (-?\d+)\}/g)) {
    assert(glyphs.has(a) && glyphs.has(b) && !pairs.has(a+b));
    pairs.set(a+b, Number(adjustment));
}

for (const pair of ['st', 'nd', 'rd', 'th']) assert(pairs.has(pair));

function draw(text, cap) {
    assert(Number.isFinite(cap) && cap > 0);
    let x = 0, prev = '', paths = '';
    for (const c of text) {
        if (c === ' ') { x += 360; prev = ''; continue; } // proof gap only
        const g = glyphs.get(c);
        assert(g, 'Unknown letter ' + c);
        x += pairs.get(prev+c) || 0;
        paths += '<path transform="translate(' + x + ' 0)" d="' + g.d + '"/>\n';
        x += g.advance;
        prev = c;
    }
    const width = Math.ceil((x+200)*cap/1000), height = Math.ceil(1300*cap/1000);
    return '<svg xmlns="http://www.w3.org/2000/svg" width="' + width + '" height="' + height +
        '">\n<rect width="100%" height="100%" fill="black"/>\n<g fill="white" transform="scale(' +
        cap/1000 + ') translate(100 1100)">\n' + paths + '</g>\n</svg>\n';
}
if (require.main === module) process.stdout.write(draw(process.argv[2] || 'st nd rd th', Number(process.argv[3] || 240)));
module.exports = { glyphs, pairs, draw };
