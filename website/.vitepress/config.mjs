import { defineConfig } from 'vitepress'
import {historyPage} from '../history.mjs'
import { mkdirSync, copyFileSync, readdirSync, writeFileSync } from 'node:fs'
import { resolve } from 'node:path'

const chapters = [
  ['项目总览与架构','start'],['项目开发过程','journey'],['手记 01 · 建工程与触摸校准','journal'],['手记 02 · 多端联调','integration'],['Keil 工程与接线','hardware'],
  ['测距、门角与告警','firmware'],['LVGL 与模拟器','display'],
  ['暖色玄关原型','prototype'],['串口协议实验室','protocol'],['电脑端上位机架构','desktop'],['C# 串口监视器','monitor'],['Web 上位机','web'],['彩色终端','terminal'],['Node 后端','backend'],['ESP32 网关','wireless'],['Android App','android'],
  ['性能诊断与拓展','debug'],['构建与下载','downloads']
]
export default defineConfig({
  lang:'zh-CN', title:'HomeGuard', description:'从 STM32F429 课程设计到多端安防系统',
  base:'/HomeGuard/', srcDir:'pages', outDir:'.vitepress/dist',
  themeConfig:{
    nav:[
      {text:'项目总览',link:'/start'},
      {text:'开发过程',link:'/journey'},
      {text:'上位机架构',link:'/desktop'},
      {text:'演进实录',link:'/history.html',target:'_blank',rel:'noopener'},
      {text:'开发手记',link:'/journal'},
      {text:'协议实验室',link:'/protocol'},
      {text:'获取软件',link:'/downloads'}
    ],
    socialLinks:[{icon:'github',link:'https://github.com/MinMie998/HomeGuard'}],
    sidebar:[
      {text:'项目总览与架构',link:'/start'},
      {text:'原始对话档案 ↗',link:'/history.html',target:'_blank',rel:'noopener'},
      ...chapters.slice(1).map(([text,path])=>({text,link:'/'+path}))
    ],
    search:{provider:'local',options:{translations:{button:{buttonText:'搜索文档',buttonAriaLabel:'搜索文档'},modal:{noResultsText:'没有找到相关内容',resetButtonTitle:'清空',footer:{selectText:'选择',navigateText:'切换',closeText:'关闭'}}}}},outline:{label:'本页内容'},docFooter:{prev:'上一章',next:'下一章'},
    sidebarMenuLabel:'目录',returnToTopLabel:'回到顶部',darkModeSwitchLabel:'主题'
  },
  async buildEnd({outDir}){
    writeFileSync(resolve(outDir,'history.html'),historyPage(outDir))
    const root=resolve('../desktop/frontend')
    mkdirSync(resolve(outDir,'demo/js'),{recursive:true})
    for(const f of ['index.html','styles.css',...readdirSync(root+'/js').filter(x=>x.endsWith('.js')).map(x=>'js/'+x)])
      copyFileSync(resolve(root,f),resolve(outDir,'demo',f))
  },
  vite:{server:{fs:{allow:[resolve('.'),resolve('../simulator/Simulator'),resolve('../simulator/DoorAnimation')]}},plugins:[{
    name:'homeguard-demo',
    configureServer(server){
      server.middlewares.use((req,res,next)=>{
        const path=req.url.split('?')[0].replace(/^\/HomeGuard\//,'/')
        if(path==='/history.html'){res.setHeader('Content-Type','text/html; charset=utf-8');res.end(historyPage());return}
        if(!/^\/demo\/(index\.html|styles\.css|js\/[\w.-]+\.js)?$/.test(path))return next()
        const file=path.slice(6)||'index.html'
        import('node:fs').then(({readFile})=>readFile(resolve('../desktop/frontend',file),(e,data)=>{
          if(e)return next()
          res.setHeader('Content-Type',({'html':'text/html','css':'text/css','js':'application/javascript'})[file.split('.').pop()]+'; charset=utf-8')
          res.end(data)
        }))
      })
    }
  }]}
})
