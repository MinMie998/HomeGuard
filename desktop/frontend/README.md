# Web 图形上位机

[电脑端源码索引](../README.md) · [完整代码讲解和半帧实验](../../website/pages/web.md) · [在线沙盒](https://minmie998.github.io/HomeGuard/demo/index.html)

安装 Node.js 后双击 [start_ui.bat](start_ui.bat)，浏览器打开 http://localhost:5173 。默认是模拟数据。直连时选二进制串口，多窗口联调选后端 SSE。

依次阅读 [数据源选择](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/app.js#L246-L284)、[拆包](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/transport.js#L188-L250)、[距离更新](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/store.js#L548-L566)、[动画循环](https://github.com/MinMie998/HomeGuard/blob/5b11989809af6e2cebaa71ef9efc56d02edf29e6/desktop/frontend/js/app.js#L746-L767)。从仓库根目录执行 `node --test tests/host_ui.test.mjs`。
