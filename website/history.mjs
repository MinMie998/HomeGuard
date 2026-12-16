import { copyFileSync, mkdirSync, readFileSync } from 'node:fs'
import { resolve } from 'node:path'
import { fileURLToPath } from 'node:url'
import { historyTasks } from './history-notes.mjs'

const root = fileURLToPath(new URL('.', import.meta.url))
const read = (f) => readFileSync(resolve(root, f), 'utf8')

export function historyPage(outDir) {
  const raw = JSON.parse(read('history-data.json'))
  const imgMap = {}
  const imgOutDir = outDir ? resolve(outDir, 'history-img') : null
  if (imgOutDir) mkdirSync(imgOutDir, { recursive: true })

  for (const m of raw.messages) {
    if (!m.images) continue
    for (const f of m.images) {
      if (imgMap[f]) continue
      const srcPath = resolve(root, f === 'warm' ? '../simulator/Simulator/preview.png' : 'pages/images/' + f)
      const outName = f === 'warm' ? 'warm-preview.png' : f
      if (imgOutDir) {
        copyFileSync(srcPath, resolve(imgOutDir, outName))
        imgMap[f] = './history-img/' + outName
      } else {
        const mime = outName.endsWith('.jpg') || outName.endsWith('.jpeg') ? 'image/jpeg' : 'image/png'
        imgMap[f] = `data:${mime};base64,` + readFileSync(srcPath).toString('base64')
      }
    }
  }

  const payload = {
    phases: raw.phases,
    messages: raw.messages,
    tasks: historyTasks(raw.messages),
    images: imgMap
  }
  return read('history-template.html').replace(
    '/*DATA*/',
    () => JSON.stringify(payload).replaceAll('<', '\\u003c')
  )
}
