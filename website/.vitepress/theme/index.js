import DefaultTheme from 'vitepress/theme'
import './style.css'
import FrameLab from '../../pages/FrameLab.vue'
export default {
  extends: DefaultTheme,
  enhanceApp({ app }) { app.component('FrameLab',FrameLab) }
}
