<script setup>
import {ref,computed} from 'vue'
const reading=ref(160), last=ref(0), count=ref(0), feedback=ref('点一个方块或间隙')
const x= computed(()=>Math.min(239,Math.max(0,40+Math.trunc((reading.value-79)*159/81))))
function select(n){
 last.value=n
 if(n)count.value++
 feedback.value=n?'命中 '+n+' 号':'落在间隙，不计数'
}
function tap(e){
 if(e.detail===0)return
 const r=e.currentTarget.getBoundingClientRect()
 const dx=Math.floor((e.clientX-r.left)*204/r.width)
 const dy=Math.floor((e.clientY-r.top)*204/r.height)
 const hit=[dx,dy].every(v=>v>=0&&v<204&&v%71<62)
 select(hit?Math.floor(dy/71)*3+Math.floor(dx/71)+1:0)
}
</script>
<template>
<section class="touchlab">
 <div>
  <div class="tiles" @click="tap">
   <button v-for="n in 9" :key="n" type="button" :class="{lit:last===n}" @click="e=>{if(!e.detail)select(n)}">{{n}}</button>
  </div>
  <output aria-live="polite">{{feedback}} · {{count}} 次</output>
 </div>
 <div class="mapping">
  <label for="rawX">横坐标读数　{{reading}}</label>
  <input type="range" min="0" max="239" id="rawX" v-model.number="reading">
  <div class="presets"><button v-for="v in [79,120,160]" :key="v" @click="reading=v">{{v}}</button></div>
  <div v-for="[k,v] in [['校准前',reading],['校准后',x]]" :key="k">
   {{k}}　X = {{v}}
   <div class="track"><i :style="{left:v/239*100+'%'}"></i></div>
  </div>
 </div>
</section>
</template>
<style scoped>
.touchlab{display:flex;align-items:center;flex-wrap:wrap;justify-content:center;gap:24px 36px;padding:24px 16px;background:#12232c;border-radius:16px;color:#fff7eb;font-size:14px;margin:22px 0}
.tiles{display:grid;width:204px;grid-template-columns:repeat(3,62px);gap:9px;cursor:crosshair}
.tiles button{background:#355568;font-size:21px;color:#fff;height:62px;border-radius:4px;touch-action:manipulation}
.tiles button.lit,.tiles button:active{background:#ffae77;color:#192831}
output{display:block;margin-top:10px;text-align:center;color:#ffe0bc}
.mapping{flex:1;min-width:195px;max-width:280px}
input{display:block;width:100%;accent-color:#ffae77;margin:12px 0}
.presets{display:flex;gap:10px;margin:16px 0}
.presets button{flex:1;border:1px solid #91a7b1;border-radius:5px;padding:4px}
.track{position:relative;height:4px;background:#526c78;border-radius:2px;margin:12px 6px 18px}
.track i{position:absolute;top:-5px;width:14px;height:14px;transform:translateX(-50%);border-radius:50%;background:#ffae77}
.mapping>div:last-child i{background:#80dcf3}
</style>
