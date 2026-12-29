// Optional offline rebuild from the original unpacked artist maps.
const sharp = require('sharp')
const path = require('node:path')
const fs = require('node:fs')
const {execFileSync} = require('node:child_process')

const root = path.join(__dirname, '..', 'Saved', 'ArmFit')
const source = name => path.join(root, name + '.png')
const intermediate = source('HandColour-x4')
const finish = name => path.join(__dirname, '..', 'Content', 'Drive', 'Hands', name + '.png')
const size = 4096
sharp.concurrency(2)
sharp.cache(false)

async function bake() {
  if (!fs.existsSync(intermediate)) {
    const dir = process.argv[2]
    if (!dir) throw Error('Pass the directory containing Real-ESRGAN NCNN Vulkan')
    execFileSync(path.join(dir,'realesrgan-ncnn-vulkan.exe'), [
      '-i',source('armColor'),'-o',intermediate,'-m',path.join(dir,'models'),
      '-n','realesrgan-x4plus','-s','4','-t','256','-j','1:1:1','-f','png'
    ], {stdio:'inherit'})
  }
  const meta = await sharp(intermediate).metadata()
  if (meta.width !== 8192 || meta.height !== 8192) throw Error('Expected the 8K x4plus pass')
  fs.mkdirSync(path.dirname(finish('armColor')), {recursive:true})
  const resize = file => sharp(file).resize(size,size,{kernel:'lanczos3'}).removeAlpha()
  const colour = await resize(intermediate).raw().toBuffer()
  const original = await resize(source('armColor')).raw().toBuffer()
  // Keep the leather dye and skin tones close to the supplied swatches.
  for (let i=0; i<colour.length; ++i) {
    colour[i] = Math.round(.72*colour[i] + .28*original[i])
  }
  const raw = {width:size, height:size, channels:3}
  await sharp(colour,{raw}).png().toFile(finish('armColor'))
  // Preserve DirectX tangent space. Treat normals as unit vectors and
  // roughness, metal and occlusion as independent linear channels.
  const normal = await resize(source('NormalDX')).raw().toBuffer()
  for (let i=0; i<normal.length; i+=3) {
    const x = normal[i]-127.5, y = normal[i+1]-127.5, z = normal[i+2]-127.5
    const scale = 127.5/Math.max(1,Math.sqrt(x*x+y*y+z*z))
    normal[i] = Math.round(127.5+x*scale)
    normal[i+1] = Math.round(127.5+y*scale)
    normal[i+2] = Math.round(127.5+z*scale)
  }
  await sharp(normal,{raw}).png().toFile(finish('NormalDX'))
  await resize(source('Surface')).png().toFile(finish('Surface'))
  for (const name of ['armColor','NormalDX','Surface']) {
    const info = await sharp(finish(name)).metadata()
    if (info.width !== size || info.height !== size || info.channels !== 3) throw Error(name)
    console.log(name,info.width,info.height,info.channels)
  }
}
bake().catch(e => {console.error(e); process.exitCode = 1})
