<script setup>
import {withBase} from 'vitepress'
import door from '../../simulator/DoorAnimation/HomeGuard_Door_Animation.gif'
import {ref} from 'vue'
const play=ref(true)
const paths=[
 ['01','第一次上板','导入官方 BSP，接好串口，从第一行 HG1 数据开始。','hardware'],
 ['02','跟踪一帧数据','拖动距离滑块，观察毫米值、小端字节和 CRC 怎样变化。','protocol'],
 ['03','重走起步的 12 条消息','从旧工程到触摸校准，亲手点一点当时的九宫格。','journal']
]
</script>
<template>
<main class="cover">
 <section class="lead">
  <div class="copy">
   <div class="eyebrow">STM32F429　 /　 ESP32-S3</div>
   <h1>HomeGuard<span>.</span></h1>
   <h2>从一块开发板到多端安防系统</h2>
   <p>门转了多少度？跟着一次开门，看看传感器数据如何变成板上的告警、电脑上的波形和手机上的状态。</p>
   <div class="buttons"><a :href="withBase('/start.html')">项目总览与架构　→</a><a :href="withBase('/demo/index.html')" target="_blank" rel="noopener">体验上位机 ↗</a></div>
   <small><a :href="withBase('/history.html')" target="_blank" rel="noopener" style="color:#ffb47f">双工具协作演进实录 ↗</a>　<a :href="withBase('/desktop.html')" style="color:#ffb47f">上位机架构与编译清单 →</a></small>
   <small>在线沙盒使用模拟数据，无需连接硬件。</small>
  </div>
  <figure>
   <div class="screen"><img v-if="play" :src="door" width="240" height="320" alt="暖色玄关原型循环演示开门、告警和关门"><button v-else @click="play=true">播放开门动画</button></div>
   <figcaption>界面原型　·　240 × 320 <button @click="play=!play">{{play?'停止动画':'播放动画'}}</button></figcaption>
  </figure>
 </section>
 <nav class="paths" aria-label="学习路径"><a v-for="[id,title,detail,path] in paths" :key="id" :href="withBase('/'+path+'.html')"><b>{{id}}　 /</b><h3>{{title}} <span>↗</span></h3><p>{{detail}}</p></a></nav>
</main>
</template>
