import {readFileSync,existsSync,readdirSync} from 'node:fs'
import {resolve} from 'node:path'
import assert from 'node:assert/strict'
const root=resolve('.vitepress/dist')
const md=readdirSync('pages').filter(x=>x.endsWith('.md'))
for(const name of [...md.map(x=>x.replace('.md','.html')),'demo/index.html','history.html']){
 const url='https://local/HomeGuard/'+name
 const html=readFileSync(resolve(root,name),'utf8')
 for(const [,s] of html.replace(/<script\b[^>]*>[\s\S]*?<\/script>/gi,'').matchAll(/(?:href|src)="([^"]+)"/g)){
   const u=new URL(s,url)
   if(u.origin!=='https://local')continue
   assert(u.pathname.startsWith('/HomeGuard/'),name+' wrong base '+s)
   const file=decodeURIComponent(u.pathname.slice('/HomeGuard/'.length))
   assert(existsSync(resolve(root,file||'index.html')),name+' missing '+file)
 }
}
console.log('Checked '+md.length+' pages and demo')
