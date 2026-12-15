<script setup>
import {ref,computed} from 'vue'
const distance=ref(300)
const hex=n=>n.toString(16).padStart(2,'0').toUpperCase()
const bytes=computed(()=>{
 const body=[1,2,3,1,0,232,3,0,0,0,distance.value&255,distance.value>>8]
 let crc=65535
 for (const byte of body){
   crc^=byte<<8
   for(let n=0;n<8;n++)crc=((crc<<1)^((crc&32768)?0x1021:0))&65535
 }
 return [165,90,...body,crc&255,crc>>8].map(hex)
})
</script>
<template>
<section class="lab">
 <label for="mm">距离　<strong>{{distance}} mm</strong>　{{distance<=300?'近距红灯亮':'距离正常'}}</label>
 <input id="mm" type="range" min="20" max="1000" v-model.number="distance">
 <div><button v-for="mm in [123,300,301,426]" :key="mm" @click="distance=mm">{{mm}} mm</button></div>
 <p>HG1 文本</p><output>HG1,{{distance}},2,0,1,{{Number(distance<=300)}},0,0</output>
 <p>02 测距帧　橙色为毫米值，蓝色为校验</p>
 <output id="frame"><span v-for="(val,i) in bytes" :key="i" :class="{mm:i===12||i===13,crc:i>=14}">{{val + (i===15 ? "" : " ")}}</span></output>
</section>
</template>
<style scoped>
.lab{background:#12232c;color:#f6f2e8;border-radius:14px;padding:22px}
.lab input{width:100%;accent-color:#ffac72;margin:16px auto;display:block}
.lab button{border:1px solid #788e9b;border-radius:6px;padding:5px 10px;margin:2px 6px 2px 0}
.lab output{font:16px/1.8 var(--vp-font-family-mono);overflow-wrap:anywhere}
.lab p{font-size:14px;margin-bottom:4px;color:#bacdd6}
.mm,strong{color:#ffac72}.crc{color:#75d7ff}
</style>
