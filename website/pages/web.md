# Web 图形端｜从字节到雷达和姿态

[GitHub 源码总索引](https://github.com/MinMie998/HomeGuard/tree/main/desktop) · [上位机选型](./desktop.md) · [通信协议](./protocol.md)

<a href="./demo/index.html" target="_blank" rel="noopener">打开在线沙盒 ↗</a>　·　[index.html](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/index.html) · [数据源切换](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/app.js#L246-L284) · [浏览器直连](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/transport.js#L490-L570) · [状态映射](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/store.js#L493-L565) · [渲染入口](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/app.js#L746-L767)

![Web 沙盒中的距离、姿态和事件流](./images/web.png)

## 从本机启动

项目用原生 HTML、CSS、JavaScript 和 Canvas。Node.js 在本地负责提供静态文件，页面没有 Vue 编译步骤。在 Windows 仓库根目录运行 `.\desktop\frontend\start_ui.bat`，使用 Chrome 或 Edge 打开 `http://localhost:5173`。服务窗口要保持运行。

| 页面选项 | 数据从哪里来 | 什么时候用 |
|---|---|---|
| 本地沙盒 | [simulator.js](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/simulator.js) | 无硬件验证动画，自动演示含模拟 PIR 与刷卡 |
| 浏览器直连 | [connectWebSerial](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/transport.js#L490-L570) | 支持 Web Serial 的 HTTPS 或 localhost 页面，点击选择串口，使用 v1 二进制 |
| 后端 SSE | [connectBackendSSE](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/transport.js#L454-L482) | 由本机 Node 占用串口，其他客户端共享。先看 [后端配置](./backend.md) |

## 读代码时先跟一条距离帧

**第一步，接收。** 在 [readLoop](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/transport.js#L523-L532) 中，浏览器异步读取字节块，`store.push(result.value)` 把它交给本地快照对象。下一个 read 不一定从帧头开始，所以 [FrameDecoder.push](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/transport.js#L188-L250) 会保留不完整的尾部，等下一批字节到达。网页自带这份解码器，改 Node 的 TypeScript 不会自动更新这里。

**第二步，解码。** [测距消息分支](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/transport.js#L81-L91) 先读状态，再读距离。传入的 data 已经从负载起点算起，`getUint16(1, true)` 的 1 是负载内偏移，true 表示小端。对于 `00 7B 00`，状态为 valid，读数为 123 mm。

```js
var status = RANGE_STATUSES[data.getUint8(0)];
if (status === undefined) return null;
return {
  kind: "range",
  reading: {
    status: status,
    distanceMm: status === "valid" ? data.getUint16(1, true) : null
  }
};
```

**第三步，更新历史。** [applyTelemetrySnapshot](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/store.js#L548-L566) 使用 `sequence + uptimeMs + receivedAt` 识别同一条读数。IMU 刷新时也会携带旧距离，这个判断避免曲线重复追加。无回波时模型内部可能使用 0 作占位，所以显示必须同时检查 rangeStatus。波形数据用 null 留空。

**第四步，画到屏幕。** [距离标签](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/app.js#L623-L635) 在 valid 分支除以 10，再调用 toFixed(1)。[frame](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/app.js#L746-L767) 按浏览器绘制节奏调用各渲染器。屏幕 FPS 与每秒收到多少传感器帧是两个量。

## 不接板，亲自验证一次半帧

在上位机沙盒页面的开发者工具 Console 中执行。下面创建独立解码器，不会修改当前页面的串口或模拟器状态。

```js
const decoder = new window.HomeGuardTransport.FrameDecoder()
const data = Uint8Array.from([
  0xa5,0x5a,1,2,3,1,0,0x4c,4,0,0,0,0x7b,0,0x56,0x20
])
console.log(decoder.push(data.slice(0,8)))  // []
console.log(decoder.push(data.slice(8))[0].reading)
// {status: "valid", distanceMm: 123}
```

想看真正的 UI 更新时，打开 [syncDom 距离分支](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/app.js#L623-L635) 设置断点，观察 state.rangeStatus 和 state.distanceMm。沙盒数据由模拟器生成，数值会变化。若要检查真实数据链路，请切到直连或后端 SSE。

## 图形效果分别画在哪里？

| 模块 | 代码入口 | 修改时要注意 |
|---|---|---|
| 雷达 | [Radar25DRenderer.render](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/radar25d.js#L211-L245) | 看读数是否有效，再调整标尺、物体与底图 |
| IMU | [角度赋值](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/store.js#L569-L597) → [相机与投影](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/imu3d.js#L81-L110) | roll、pitch、turn 已是度。不要再次除以 10 |
| 波形 | [历史采样](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/store.js#L769-L790) → [drawSeries](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/charts.js#L215-L246) | raw 六轴值按这里的量程换算，角度曲线与原始轴不同 |
| 事件 | [安防与刷卡映射](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/store.js#L514-L530) → [renderEvents](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/app.js#L532-L555) | 缺少 06 或 07 帧时不能仅凭沙盒表现认定板端支持 |

3D 的投影只有几行。这里把相机坐标变成屏幕坐标，距离越远，投影越小。`Math.max(0.6, z)` 限制分母，避免靠近相机时无限放大。

```js
function project(vCam) {
  var z = camDist + vCam[2];
  var f = scale / Math.max(0.6, z);
  return [cx + vCam[0] * f, cy - vCam[1] * f, z];
}
```

核对连接切换和断线逻辑可从仓库根执行 `node --test tests/host_ui.test.mjs`。对应 [浏览器逻辑测试](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/tests/host_ui.test.mjs)。网页提供的归零和阈值演示不代表固件已实现下行指令。
