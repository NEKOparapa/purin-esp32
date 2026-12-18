<div align="center">

<img src="https://raw.githubusercontent.com/NEKOparapa/purin-desktop/main/public/app-icon.png" width="96" alt="Purin ESP32 Logo" />

# Purin ESP32

**安静不打扰的墨水屏 AI 伴侣终端**

远离发光屏幕的信息洪流——在一块纸感墨水屏上沉浸阅读、盲操长时录音，在「为你」里查看准备好的资料和跟进事项。

<p>
  <img src="https://img.shields.io/badge/Chip-ESP32--S3-EA580C?style=flat-square&logo=espressif" alt="ESP32-S3" />
  <img src="https://img.shields.io/badge/Display-3.97%22%20480%C3%97800%20E--Ink-18181B?style=flat-square" alt="E-Ink Display" />
  <img src="https://img.shields.io/badge/Audio-Dual--Mic%20Opus-18181B?style=flat-square" alt="Dual-Mic Opus" />
  <img src="https://img.shields.io/badge/Network-Wi--Fi%20%C2%B7%204G%20LTE-18181B?style=flat-square" alt="Wi-Fi and 4G" />
  <img src="https://img.shields.io/badge/Framework-ESP--IDF%205.5%20%C2%B7%20LVGL%209-18181B?style=flat-square" alt="ESP-IDF & LVGL" />
</p>

<p>
  <a href="https://github.com/NEKOparapa/Purin">🧠 Purin 核心大脑</a> ·
  <a href="https://github.com/NEKOparapa/purin-desktop">💻 Desktop 桌面端</a> ·
  <a href="https://github.com/NEKOparapa/purin-mobile">📱 Mobile 移动端</a> ·
  <b>📟 ESP32 墨水屏终端</b>
</p>

</div>

---

## ✨ 为什么需要一块墨水屏伴侣？

手机与电脑承载了太多通知噪音，而有些时刻你只想静下心读几页书、录下一场漫谈，或是在书桌一角放一块不会刺眼发光的专注提示牌。**Purin ESP32**（基于 Metalio E-Ink 4 硬件平台）将 [Purin](https://github.com/NEKOparapa/Purin) 执事带入真实物理桌面，做一件克制、温润的随身器物。

<table>
  <tr>
    <td width="50%" valign="top">
      <h3>📚 纸感阅读 & AI 远程推书</h3>
      <p>480×800 竖屏精致排版，支持触摸与实体音量键翻页。既可直读 SD 卡本地 TXT 藏书，也能让 Purin <b>从云端为你推送专属文章或连载章节</b>；退出时可选同步阅读进度，读完即可与执事畅聊书中段落。</p>
    </td>
    <td width="50%" valign="top">
      <h3>🎙️ 实体键盲操录音 & 无缝切片</h3>
      <p>长按实体键 2 秒即启动双麦克风混音与 Opus 高效落盘。会议或灵感迸发时，<b>无需停录即可一键截取最近 15 分钟至 2 小时音频上传</b>，由服务端后台转写提炼并写入长期记忆，现场采集全程零中断。</p>
    </td>
  </tr>
  <tr>
    <td width="50%" valign="top">
      <h3>📄 为你准备的资料与跟进</h3>
      <p>从首页打开<b>「为你」</b>，按页浏览资料和跟进事项，点开资料即可阅读全文。已读、归档、暂停和恢复跟进会同步到同一会话的电脑和手机。普通提醒由电脑和手机接收，墨水屏的提示卡片由独立连接器控制。</p>
    </td>
    <td width="50%" valign="top">
      <h3>📷 独立扫码配对 & 双网漫游</h3>
      <p>告别繁琐的硬编码烧录——板载摄像头支持<b>墨水屏 1-bit 实时取景框扫码配对</b>，识别成功伴随清脆短震反馈。内置 Wi-Fi 扫描与 <b>NT26 4G 蜂窝网络</b>无缝切换，带出家门依然时刻在线。</p>
    </td>
  </tr>
</table>

---

## 🎛️ 硬件与远程能力一览

### 硬件平台规格（Metalio E-Ink 4）

| 模块 | 规格配置 |
| :--- | :--- |
| **主控与存储** | ESP32-S3（16 MB Flash · Octal PSRAM）+ MicroSD 扩展卡槽 |
| **显示与触控** | 3.97 英寸 480×800 竖屏墨水屏（SSD1677）+ 电容全屏触控（CST816S） |
| **音频与感知** | 双通道 I2S 数字麦克风、本地 WAV 音频回放、板载 USB UVC 扫码摄像头 |
| **通信与反馈** | 2.4 GHz Wi-Fi + 板载 4G LTE 模组、触觉震动马达、BQ27220 电量计 |

### Purin 可远程调度的硬件连接器

每一项连接器均可在机身 **「设置 → 连接器」** 中独立开关，把控制权交还给你：

- **🃏 提示卡片**：在墨水屏推送醒目的标题与长文便签，支持滑动阅读与一键已读确认。
- **⏱️ 专注计时器**：一句话启动桌面番茄钟倒计时，断网独立走时，到点屏幕提示并联动轻震。
- **📖 书库管理**：让 Agent 查看你的随身书架、远程投递新书与追加章节，或协同共读当前页码。
- **📳 触觉震动 & 🔊 音频播放**：发送克制的短震脉冲或播放提示音，在静音场合也能温柔提醒。

---

## 🚀 快速刷机与配对

基于 **ESP-IDF 5.5.4** 构建，首次编译将自动拉取锁定版本的 LVGL 与 Opus 编码组件：

```powershell
# 1. 编译并烧录固件（将 COM9 替换为实际串口）
idf.py set-target esp32s3
idf.py build
idf.py -p COM9 flash

# 2. 脱离电脑，开机连接网络并扫码配对
# 在机身进入「设置 → 网络」连入 Wi-Fi 或移动网络，
# 打开「设置 → 设备配对 → 扫码配对」，对准 Purin 管理后台二维码即可完成绑定。
```

---

<div align="center">
  <sub>Part of the <a href="https://github.com/NEKOparapa/Purin">Purin</a> Ecosystem · 不发光的屏幕，留给深度阅读与安静思考的时间。</sub>
</div>
