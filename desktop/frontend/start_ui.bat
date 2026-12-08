@echo off
cd /d "%~dp0"
echo Starting HomeGuard Host UI on http://localhost:5173 ...
start "" "http://localhost:5173"
node -e "const http=require('http'),fs=require('fs'),path=require('path');const root=process.cwd();const mime={'.html':'text/html;charset=utf-8','.css':'text/css;charset=utf-8','.js':'application/javascript;charset=utf-8','.json':'application/json;charset=utf-8'};http.createServer((req,res)=>{const rel=(req.url==='/'?'/index.html':req.url.split('?')[0]);const file=path.join(root,rel);if(file.startsWith(root)&&fs.existsSync(file)&&fs.statSync(file).isFile()){res.writeHead(200,{'Content-Type':mime[path.extname(file)]||'application/octet-stream'});fs.createReadStream(file).pipe(res);}else{res.writeHead(404);res.end('Not found');}}).listen(5173,'localhost',()=>console.log('HomeGuard UI listening on http://localhost:5173'));"
