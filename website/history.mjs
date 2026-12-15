import { readFileSync } from 'node:fs'
import { resolve } from 'node:path'
import { fileURLToPath } from 'node:url'

const root = fileURLToPath(new URL('.', import.meta.url))
const read = (f) => readFileSync(resolve(root, f), 'utf8')
const imgCache = new Map()
const img = (f) => {
  if (imgCache.has(f)) return imgCache.get(f)
  const mime = f.endsWith('.jpg') || f.endsWith('.jpeg') ? 'image/jpeg' : 'image/png'
  const uri =
    `data:${mime};base64,` +
    readFileSync(
      resolve(root, f === 'warm' ? '../simulator/Simulator/preview.png' : 'pages/images/' + f)
    ).toString('base64')
  imgCache.set(f, uri)
  return uri
}

export function historyPage() {
  const raw = JSON.parse(read('history-data.json'))
  const imgMap = {}
  for (const m of raw.messages) {
    if (m.images) {
      for (const f of m.images) {
        if (!imgMap[f]) imgMap[f] = img(f)
      }
    }
  }
  const payload = {
    phases: raw.phases,
    messages: raw.messages,
    images: imgMap
  }
  return read('history-template.html').replace(
    '/*DATA*/',
    () => JSON.stringify(payload).replaceAll('<', '\\u003c')
  )
}
