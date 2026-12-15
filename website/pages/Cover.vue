<script setup>
import {withBase} from 'vitepress'
import door from '../../simulator/DoorAnimation/HomeGuard_Door_Animation.gif'
import {ref} from 'vue'
const play=ref(true)
const paths=[
 ['01','电脑端 3+1 上位机架构','C# 监视器、Web 图形端、Node 共用后端与彩色终端目录及编译清单。','desktop.html',false],
 ['02','串口协议实验室','拖动距离滑块，观察毫米值、小端字节和 CRC 怎样变化。','protocol.html',false],
 ['03','项目开发过程与交付','按阶段查看需求、方案、代码产物和验证结果。','journey.html',false]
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
   <div class="buttons"><a :href="withBase('/start.html')">项目总览与架构　→</a><a :href="withBase('/journey.html')">项目开发过程　→</a><a :href="withBase('/demo/index.html')" target="_blank" rel="noopener">体验上位机 ↗</a></div>
   <small><a :href="withBase('/desktop.html')" style="color:#ffb47f">上位机架构与编译清单 →</a>　·　<a :href="withBase('/history.html')" target="_blank" rel="noopener">按时间查原始对话 ↗</a>　·　在线沙盒使用模拟数据，无需连接硬件。</small>
  </div>
  <figure>
   <div class="screen"><img v-if="play" :src="door" width="240" height="320" alt="暖色玄关原型循环演示开门、告警和关门"><button v-else @click="play=true">播放开门动画</button></div>
   <figcaption>界面原型　·　240 × 320 <button @click="play=!play">{{play?'停止动画':'播放动画'}}</button></figcaption>
  </figure>
 </section>
 <nav class="paths" aria-label="学习路径"><a v-for="[id,title,detail,path,ext] in paths" :key="id" :href="withBase('/'+path)" :target="ext?'_blank':undefined" :rel="ext?'noopener':undefined"><b>{{id}}　 /</b><h3>{{title}} <span>↗</span></h3><p>{{detail}}</p></a></nav>
</main>
</template>
