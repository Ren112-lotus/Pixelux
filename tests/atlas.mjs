// Static distribution test. No browser, DOM or network access is required.
import { readFileSync } from 'node:fs';
import { Script } from 'node:vm';
import { resolve, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';
import assert from 'node:assert/strict';

const root=dirname(dirname(fileURLToPath(import.meta.url)));
const file=resolve(root,process.argv[2] || 'dist/Pixelux-Effects.html');
const directory=resolve(root,process.argv[3] || 'build/comparisons');
const html=readFileSync(file,'utf8');
const script=html.slice(html.indexOf('<script>')+8,html.lastIndexOf('</script>'));
new Script(script,{filename:'atlas.js'}); // Compile without running the embedded app.
assert(!html.includes('{{CATALOGUE}}') && !html.includes('{{PICTURES}}') && !html.includes('{{ICON}}'));
assert(!/\b(?:src|href)="https?:/i.test(html));
const json=name=>{
    const tag='const '+name+'=';
    const from=script.indexOf(tag)+tag.length;
    return JSON.parse(script.slice(from,script.indexOf(';\n',from)));
};
const data=json('data');
const images=json('images');
const ids=[...html.matchAll(/\sid="([^"]+)"/g)].map(m=>m[1]);
assert.equal(new Set(ids).size,ids.length,'duplicate HTML id');
for(const [,id] of script.matchAll(/\$\('([^']+)'\)/g)) assert(ids.includes(id),'unknown id '+id);
assert.equal(data.entries.length,154);
assert.equal(data.entries.filter(entry=>entry.star).length,19);
assert.equal(data.groups.length,10);
const distinct=new Set();
for(const [i,e] of data.entries.entries()){
    assert.equal(e.id,i+1);
    assert(e.name && e.jp && e.tip && e.api && data.groups[e.group]);
    assert(e.changed>=32 && e.changed<=e.width*e.height);
    assert.notEqual(e.on,e.off,'identical image references');
    for(const mode of ['on','off']){
        distinct.add(e[mode]);
        const png=Buffer.from(images[e[mode]],'base64');
        assert.equal(png.toString('ascii',1,4),'PNG');
        assert.equal(png.readUInt32BE(16),e.width);
        assert.equal(png.readUInt32BE(20),e.height);
        const source=resolve(directory,String(e.id).padStart(3,'0')+'-'+mode+'.png');
        assert(png.equals(readFileSync(source)),'image differs from '+source);
    }
}
assert.equal(distinct.size,images.length);
console.log('Atlas syntax, references and all 308 PNG payloads passed ('+images.length+' unique images).');
