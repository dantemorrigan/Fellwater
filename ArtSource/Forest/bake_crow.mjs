// Bake the original rig's fly cycle into a shared vertex cache for the flock.
// From the project root, install three@0.180.0 in Saved/ForestBake and run
// node ArtSource/Forest/bake_crow.mjs. The game needs only HoodedCrow.bin.
import {mkdirSync, readFileSync, writeFileSync, copyFileSync, unlinkSync} from 'node:fs';
import {createRequire} from 'node:module';
import {pathToFileURL} from 'node:url';
import {resolve} from 'node:path';

const tools = resolve('Saved/ForestBake');
const require = createRequire(resolve(tools, 'package.json'));
const moduleURL = name => pathToFileURL(require.resolve('three/examples/jsm/' + name));
const {MeshoptDecoder} = await import(moduleURL('libs/meshopt_decoder.module.js'));
const {GLTFLoader} = await import(moduleURL('loaders/GLTFLoader.js'));
const {AnimationMixer, Vector3, Matrix4} = await import(pathToFileURL(resolve(tools, 'node_modules/three/build/three.module.js')));
const glb = readFileSync('ArtSource/Forest/HoodedCrow.glb');
const end = 20 + glb.readUInt32LE(12);
const doc = JSON.parse(glb.subarray(20, end));
const binary = glb.subarray(end + 8);

// The base-colour atlas is a KTX2 image. Project it to vertex colours
// once to avoid a second runtime asset and per-bird texture bindings.
const atlas = doc.textures[doc.materials[0].pbrMetallicRoughness.baseColorTexture.index];
const image = doc.images[atlas.extensions.KHR_texture_basisu.source];
const view = doc.bufferViews[image.bufferView];
const basis = resolve(tools, 'node_modules/three/examples/jsm/libs/basis/basis_transcoder');
const helper = resolve(tools, 'crow_basis.cjs');
copyFileSync(basis + '.js', helper);
const init = require(helper);
unlinkSync(helper);
const decoder = await init({wasmBinary: readFileSync(basis + '.wasm')});
decoder.initializeBasis();
const ktx = new decoder.KTX2File(binary.subarray(view.byteOffset, view.byteOffset + view.byteLength));
const width = ktx.getWidth(), height = ktx.getHeight();
const pixels = new Uint8Array(width * height * 4);
if (!ktx.startTranscoding() || !ktx.transcodeImage(pixels, 0, 0, 0, 13, 0, -1, -1)) {
    throw new Error('Could not read the original colour atlas.');
}
ktx.close();
ktx.delete();

doc.materials = [{}];
doc.images = doc.textures = [];
doc.extensionsRequired = doc.extensionsUsed = ['EXT_meshopt_compression', 'KHR_mesh_quantization'];
doc.buffers[0].uri = 'data:application/octet-stream;base64,' + binary.toString('base64');
globalThis.ProgressEvent ??= class extends Event {};
const {scene, animations} = await new GLTFLoader().setMeshoptDecoder(MeshoptDecoder).parseAsync(JSON.stringify(doc), '');
const model = scene.getObjectByName('hooded-crow');
const {attributes, index} = model.geometry;
const cycle = animations.find(a => a.name === 'fly');
const mixer = new AnimationMixer(scene);
mixer.clipAction(cycle).play();
const frames = 12, count = attributes.position.count;
const colors = new Uint8Array(count * 4);
const indices = new Uint16Array(index.array);
const poses = new Float32Array(count * 6 * frames);
for (let vertex = 0; vertex < count; vertex++) {
    const u = attributes.uv.getX(vertex), v = attributes.uv.getY(vertex);
    const offset = 4 * (Math.floor((u % 1) * width) + width * Math.floor((v % 1) * height));
    for (let i = 0; i < 3; i++) {
        const value = pixels[offset + i] / 255;
        colors[vertex * 4 + i] = Math.max(1, Math.round(255 * Math.pow(value, 2.2)));
    }
    colors[vertex * 4 + 3] = 255;
}
const point = new Vector3(), normal = new Vector3();
for (let frame = 0; frame < frames; frame++) {
    mixer.setTime((frame + 1) / 30);
    scene.updateMatrixWorld(true);
    const bones = model.skeleton.bones.map((bone, i) =>
        new Matrix4().multiplyMatrices(bone.matrixWorld, model.skeleton.boneInverses[i]));
    const blend = new Matrix4();
    for (let vertex = 0; vertex < count; vertex++) {
        blend.elements.fill(0);
        for (let j = 0; j < 4; j++) {
            const weight = attributes.skinWeight.getComponent(vertex, j);
            if (!weight) continue;
            const bone = bones[attributes.skinIndex.getComponent(vertex, j)];
            for (let k = 0; k < 16; k++) blend.elements[k] += weight * bone.elements[k];
        }
        point.fromBufferAttribute(attributes.position, vertex).applyMatrix4(blend);
        normal.fromBufferAttribute(attributes.normal, vertex).transformDirection(blend);
        // glTF +Z forward, +Y up to Unreal +X forward, +Z up.
        poses.set([point.z * 100, -point.x * 100, point.y * 100,
            normal.z, -normal.x, normal.y], (frame * count + vertex) * 6);
    }
}
if (!poses.every(Number.isFinite)) throw new Error('Invalid vertex data');
const header = new Uint32Array([count, indices.length, frames]);
mkdirSync('Content/Forest', {recursive: true});
writeFileSync('Content/Forest/HoodedCrow.bin', Buffer.concat(
    [header, indices, colors, poses].map(data => Buffer.from(data.buffer))));
console.log(count, 'vertices,', indices.length / 3, 'triangles,', frames, 'poses.');
