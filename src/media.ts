// The portable edition embeds the same resources and materializes only the ones in use.
declare global {
  interface Window {
    yosemiteMedia?: Record<string, [string, string]>
  }
}
const cache = new Map<string, string>()
export function media(path: string) {
  const dict = window.yosemiteMedia
  if (!dict) return './' + path
  if (cache.has(path)) return cache.get(path)!
  const [mime, encoded] = dict[path]
  const chunks = []
  for (let offset = 0; offset < encoded.length; offset += 65536) {
    const bytes = atob(encoded.slice(offset, offset + 65536))
    const out = new Uint8Array(bytes.length)
    for (let i = 0; i < bytes.length; i++) out[i] = bytes.charCodeAt(i)
    chunks.push(out)
  }
  const url = URL.createObjectURL(new Blob(chunks, { type: mime }))
  cache.set(path, url)
  delete dict[path]
  return url
}
