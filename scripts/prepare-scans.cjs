// Optional offline asset bake. See SCANS.md for source descriptions and setup.
const fs = require('node:fs')
const path = require('node:path')
const sharp = require('sharp')
const cache = path.resolve(process.argv[2] || path.join(require('node:os').tmpdir(), 'yosemite-scans'))
const out = path.resolve(__dirname, '../native/Land')
fs.mkdirSync(cache, {recursive: true})

async function get(id, format, suffix, library = 'Models') {
  const name = id + suffix
  const file = path.join(cache, name)
  if (!fs.existsSync(file)) {
    const url = 'https://dl.polyhaven.org/file/ph-assets/' + library + '/' + format + '/' + id + '/' + name
    const res = await fetch(url)
    if (!res.ok) throw Error(url + ' ' + res.status)
    fs.writeFileSync(file, Buffer.from(await res.arrayBuffer()))
  }
  return fs.readFileSync(file)
}

async function bakeGrain() {
  // Isolate the crystal pattern inside one slab, excluding all grout.
  const raw = await get('granite_tile_03', 'jpg/2k', '_diff_2k.jpg', 'Textures')
  const patch = sharp(raw).extract({left:80,top:170,width:512,height:512}).greyscale()
  const grain = await patch.clone().raw().toBuffer()
  const base = await patch.clone().blur(12).raw().toBuffer()
  for (let i=0;i<grain.length;i++)
    grain[i] = Math.min(255, Math.max(0, 128 + 2*(grain[i]-base[i])))
  await sharp(grain,{raw:{width:512,height:512,channels:1}}).webp({quality:94})
    .toFile(path.join(out,'scanGrain.webp'))
}

// Reconstruct a tangent at every original UV split before reducing geometry.
// Input UV origin is top left. The supplied normal map is OpenGL (+Y).
function basis(pos, uv, normal, triangles) {
  const tangents = new Float32Array(pos.length)
  const bitangents = new Float32Array(pos.length)
  for (let j = 0; j < triangles.length; j += 3) {
    const [a,b,c] = triangles.subarray(j,j+3)
    const dx = uv[b*2]-uv[a*2], dy = uv[b*2+1]-uv[a*2+1]
    const ex = uv[c*2]-uv[a*2], ey = uv[c*2+1]-uv[a*2+1]
    const det = dx*ey-dy*ex
    if (Math.abs(det) < 1e-12) continue
    for (let k = 0; k < 3; ++k) {
      const u = pos[b*3+k]-pos[a*3+k], v = pos[c*3+k]-pos[a*3+k]
      for (const i of [a,b,c]) {
        tangents[3*i+k] += (ey*u-dy*v)/det
        bitangents[3*i+k] += (dx*v-ex*u)/det
      }
    }
  }
  return i => {
    const [x,y,z] = normal.subarray(3*i,3*i+3)
    const [a,b,c] = tangents.subarray(3*i,3*i+3)
    const [u,v,w] = bitangents.subarray(3*i,3*i+3)
    const d = x*a+y*b+z*c
    const l = Math.hypot(a-d*x,b-d*y,c-d*z)
    if (l < 1e-8) return Math.abs(y) < .99 ? [-z,0,x,1] : [1,0,0,1]
    return [(a-d*x)/l,(b-d*y)/l,(c-d*z)/l, (y*c-z*b)*u+(z*a-x*c)*v+(x*b-y*a)*w < 0 ? -1 : 1]
  }
}
async function bake(s, id, name, triangles, resolution) {
  const dest = path.join(out, name)
  const g = JSON.parse(await get(id,'gltf/1k','_1k.gltf'))
  const bin = await get(id,'gltf/8k','.bin')
  if (g.nodes.length !== 1 || g.nodes[0].mesh !== 0 || bin.length !== g.buffers[0].byteLength)
    throw Error('Unexpected glTF ' + id)
  const mesh = g.meshes[0].primitives[0]
  function values(i) {
    const a = g.accessors[i], view = g.bufferViews[a.bufferView]
    const type = {5126:Float32Array,5125:Uint32Array,5123:Uint16Array}[a.componentType]
    const length = {SCALAR:1,VEC2:2,VEC3:3}[a.type]*a.count
    if (view.byteStride || !length) throw Error('Unsupported accessor')
    return new type(bin.buffer,bin.byteOffset+(view.byteOffset||0)+(a.byteOffset||0),length)
  }
  const {POSITION,NORMAL,TEXCOORD_0} = mesh.attributes
  const pos = values(POSITION), n = values(NORMAL), uv = values(TEXCOORD_0)
  const ix = new Uint32Array(values(mesh.indices))
  const tangent = basis(pos,uv,n,ix)
  const attrs = new Float32Array(5*pos.length/3)
  for (let i=0;i<pos.length/3;i++) attrs.set([n[i*3],n[i*3+1],n[i*3+2],uv[i*2],uv[i*2+1]],i*5)
  const [indices] = s.simplifyWithAttributes(ix,pos,3,attrs,5,[.024,.024,.024,.25,.25],
    null,3*triangles,.05,['Prune'])
  const [remap,count] = s.compactMesh(indices)
  if (!count || count >= 65536) throw Error('Index range')
  const v = new Float32Array(count*12)
  const {min,max} = g.accessors[POSITION]
  const scale = id.startsWith('dead') ? 1 : 2.2 / Math.max(max[0]-min[0],max[2]-min[2])
  for (let i=0;i<remap.length;i++) {
    if (remap[i] >= count) continue
    const x = pos[i*3]-(min[0]+max[0])*.5, z = pos[i*3+2]-(min[2]+max[2])*.5
    v.set([x*scale,pos[i*3+1]*scale,z*scale,uv[i*2],n[i*3],n[i*3+1],n[i*3+2],uv[i*2+1],
      ...tangent(i)],remap[i]*12)
  }
  if (!v.every(Number.isFinite)) throw Error('Invalid mesh')
  fs.writeFileSync(dest+'.mesh',Buffer.from(v.buffer))
  fs.writeFileSync(dest+'.idx',Buffer.from(new Uint16Array(indices).buffer))
  console.log(id,ix.length/3,'=>',indices.length/3,'triangles,',count,'vertices')
  async function rgb(channel,res) {
    const file = await get(id,'jpg/'+res,'_'+channel+'_'+res+'.jpg')
    return sharp(file).resize(resolution).toColourspace('srgb').raw().toBuffer()
  }
  const color = await rgb('diff','2k'), normal = await rgb('nor_gl','2k')
  const ao = await rgb('ao','1k'), rough = await rgb('rough','1k')
  for (let i=0;i<color.length;i+=3) {
    // Bake cavity occlusion into albedo. Store roughness in unused normal Z.
    const cavity = .55+.45*ao[i]/255
    for (let c=0;c<3;++c) color[i+c] = Math.round(color[i+c]*cavity)
    normal[i+2] = rough[i]
  }
  const config = {raw:{width:resolution,height:resolution,channels:3}}
  await sharp(color,config).webp({quality:92}).toFile(dest+'.webp')
  await sharp(normal,config).webp({quality:96, smartSubsample:true}).toFile(dest+'NR.webp')
}

;(async()=>{
  const {MeshoptSimplifier:s} = await import('meshoptimizer')
  await s.ready
  await bakeGrain()
  await bake(s,'namaqualand_boulder_03','scanTalus',4100,1024)
  await bake(s,'namaqualand_boulder_06','scanLedge',4800,1024)
  await bake(s,'dead_tree_trunk_02','scanTimber',8300,1536)
})().catch(e=>{console.error(e);process.exitCode=1})
