// Run with Node and sharp. Keep source scans independent from the knight's maps.
const sharp = require('sharp');
const path = require('node:path');
const fs = require('node:fs');
const output = path.resolve(__dirname, '../../../Saved/Work');
const size = 4096;
const file = name => path.join(__dirname, name);

async function finishMap() {
    const channels = [
        'brown_leather_albedo_2k', 'brown_leather_rough_2k', 'rusty_metal_02_rough_2k',
    ];
    const packed = Buffer.alloc(size * size * 3);
    for (const [index, key] of channels.entries()) {
        const tile = await sharp(file(key + '.jpg')).extend({
            left:8, right:8, top:8, bottom:8, extendWith:'repeat',
        }).greyscale().png().toBuffer();
        const data = await sharp(tile).resize(size + 32, size + 32, {kernel:sharp.kernel.mks2021})
            .sharpen({sigma:.78, m1:.4, m2:.7})
            .extract({left:16, top:16, width:size, height:size}).greyscale().raw().toBuffer();
        if (data.length !== size * size) throw new Error(key);
        for (let i=0; i<data.length; ++i) packed[3*i+index] = data[i];
    }
    await sharp(packed, {raw:{width:size,height:size,channels:3}})
        .png().toFile(path.join(output,'T_CoachFinish.png'));
}

async function embossMap() {
    // Align one run of perforations to the padded channels. The soft surround
    // removes illumination from the original photograph and hides the tile ends.
    const photo = sharp(file('SeatDetail.png'));
    const src = await photo.greyscale().blur(.95).raw().toBuffer();
    const base = await photo.clone().blur(15).greyscale().raw().toBuffer();
    const width=144, height=384;
    const strip=Buffer.alloc(width*height);
    for (let y=0; y<height; ++y) {
        for (let x=0; x<width; ++x) {
            const offset = x-width/2;
            const u = Math.round(70+.797*y+.604*offset);
            const v = Math.round(298-.604*y+.797*offset);
            const p = 460*v+u;
            const fade = Math.min(1, y/18, (height-1-y)/18, x/28, (width-1-x)/28);
            strip[y*width+x]=Math.max(0,Math.min(255,192+4.25*fade*(src[p]-base[p])));
        }
    }
    await sharp(strip,{raw:{width,height,channels:1}}).resize(256,512,{fit:'fill',kernel:sharp.kernel.mks2021})
        .sharpen({sigma:.8, m1:.36, m2:.8}).greyscale().png().toFile(path.join(output,'T_SeatEmboss.png'));
}

sharp.concurrency(2);
fs.mkdirSync(output,{recursive:true});
embossMap().then(finishMap).catch(error=>{console.error(error); process.exitCode=1;});
