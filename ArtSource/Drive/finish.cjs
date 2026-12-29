// Keep the driver's finish independent of the knight's original masks.
// Run with Node.js and sharp from the project checkout before importing.
const sharp = require('sharp');
const path = require('node:path');
const fs = require('node:fs');
const work = path.resolve(__dirname, '../../Saved/Work');
const size = 4096;
const channels = ['Scratches005', 'Steel_Roughness', 'Leather_Roughness'];

async function pack() {
    sharp.concurrency(2);
    const pixels = Buffer.alloc(size * size * channels.length);
    for (const [channel, name] of channels.entries()) {
        const source = path.resolve(__dirname, '../Knight/Surfaces', name + '.png');
        const input = sharp(source);
        const {width, height} = await input.metadata();
        if (width !== height || size % width) throw new Error(name);
        // Wrap the filter across the tile boundary, then remove the margin.
        const margin = 8 * size / width;
        const tile = await input.extend({top:8, bottom:8, left:8, right:8, extendWith:'repeat'})
            .greyscale().png().toBuffer();
        const data = await sharp(tile).resize(size + 2 * margin, size + 2 * margin,
            {kernel: sharp.kernel.mks2021}).sharpen({sigma:0.85, m1:0.4, m2:0.8})
            .extract({left:margin, top:margin, width:size, height:size})
            .greyscale().raw().toBuffer();
        if (data.length !== size * size) throw new Error(name);
        for (let i=0; i<data.length; ++i) pixels[3*i + channel] = data[i];
        console.log(name, width, '->', size, 'RGB'[channel]);
    }
    fs.mkdirSync(work, {recursive:true});
    const output = path.join(work, 'T_SaloonWear.png');
    await sharp(pixels, {raw:{width:size, height:size, channels:3}}).png().toFile(output);
    console.log((await sharp(output).stats()).channels.map(c=>[c.min, c.mean, c.max]));
}

pack().catch(error => { console.error(error); process.exitCode = 1; });
