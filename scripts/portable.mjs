import { build } from 'vite'
import { readFileSync, writeFileSync, readdirSync } from 'node:fs'
import { extname } from 'node:path'

const result = await build({
  base: './',
  build: {
    write: false,
    assetsInlineLimit: 220000,
    rolldownOptions: { output: { codeSplitting: false } },
  },
})
const outputs = (Array.isArray(result) ? result[0] : result).output
const html = outputs.find((file) => file.fileName === 'index.html').source
const js = outputs.find((file) => file.type === 'chunk' && file.isEntry).code
const css = outputs.find((file) => file.fileName.endsWith('.css')).source
const assets = {}
const mime = {
  '.webp': 'image/webp',
  '.bin': 'application/octet-stream',
  '.json': 'application/json',
  '.mp3': 'audio/mpeg',
  '.txt': 'text/plain;charset=utf-8',
  '.svg': 'image/svg+xml',
}
function encode(file) {
  return readFileSync('public/' + file).toString('base64')
}
function data(file) {
  return 'data:' + mime[extname(file)] + ';base64,' + encode(file)
}
for (const item of readdirSync('public', { recursive: true, withFileTypes: true })) {
  if (!item.isFile()) continue
  const file = item.parentPath.replace(/^public\/?/, '')
  const key = (file ? file + '/' : '') + item.name
  if (mime[extname(key)]) assets[key] = [mime[extname(key)], encode(key)]
}
const page = html
  .replace(/<script type="module".*?<\/script>/, '')
  .replace(/<link rel="preload".*?>/, '')
  .replaceAll('./mark.svg', data('mark.svg'))
  .replace('./images/tunnel-small.webp', data('images/tunnel-small.webp'))
  .replace(
    /<link rel="stylesheet".*?>/,
    () => '<style>' + css.replace('../map/relief.webp', data('map/relief.webp')) + '</style>',
  )
  .replace(
    '</body>',
    () =>
      '<script>window.yosemiteMedia=' +
      JSON.stringify(assets) +
      '</script><script type="module">' +
      js.replace(/<\/script/gi, '<\\/script') +
      '</script></body>',
  )
writeFileSync('Yosemite.html', page)
console.log('Yosemite.html pronto para abrir sem servidor')
