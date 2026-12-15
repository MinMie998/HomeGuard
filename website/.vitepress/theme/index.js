import DefaultTheme from 'vitepress/theme'
import './style.css'
import FrameLab from '../../pages/FrameLab.vue'
import TouchLab from '../../pages/TouchLab.vue'
export default {
  extends: DefaultTheme,
  enhanceApp({ app }) {
    app.component('FrameLab',FrameLab)
    app.component('TouchLab',TouchLab)
  }
}
