#pragma once
/**
 * I18n - 多语言支持
 *
 * 使用 X-macro 模式，所有字符串集中定义在 STR_TABLE 中。
 * 自动生成 Str 枚举和三种语言的字符串数组（简体中文 / 繁體中文 / English）。
 *
 * 用法：将硬编码中文替换为 L(Str::xxx)
 *   旧：drawText(... "系统设置" ...)
 *   新：drawText(... L(Str::kSystemSettings) ...)
 *
 * 新增字符串只需在 STR_TABLE 中添加一行：
 *   STR(key, "简体中文", "繁體中文", "English")
 * 三列的格式符（%d/%s/%zu/...）个数、顺序、类型必须一致；英文列不得含中文字符。
 *
 * 只在一处使用、没有对应 key 的字符串可用 L3("简体", "繁體", "English")。
 */

#include "CrossPointSettings.h"

// ═══════════════════════════════════════════════════════════════
//  字符串表定义（每种语言各一列，简体中文 | 繁體中文 | English）
// ═══════════════════════════════════════════════════════════════
#define STR_TABLE \
  /* --- 通用按钮/操作 --- */ \
  STR(kBack,              "\xC2\xAB 返回",          "\xC2\xAB 返回", "\xC2\xAB Back") \
  STR(kBackShort,         "返回",            "返回", "Back") \
  STR(kConfirm,           "确认",            "確認", "OK") \
  STR(kCancel,            "取消",            "取消", "Cancel") \
  STR(kSelect,            "选择",            "選擇", "Select") \
  STR(kUp,                "上",              "上", "Up") \
  STR(kDown,              "下",              "下", "Down") \
  STR(kLeft,              "左",              "左", "Left") \
  STR(kRight,             "右",              "右", "Right") \
  STR(kDone,              "完成",            "完成", "Done") \
  STR(kRefresh,           "刷新",            "刷新", "Refresh") \
  STR(kConnect,           "连接",            "連接", "Connect") \
  STR(kScan,              "扫描",            "掃描", "Scan") \
  STR(kOpen,              "打开",            "打開", "Open") \
  STR(kDownload,          "下载",            "下載", "Get") \
  STR(kClear,             "清除",            "清除", "Clear") \
  STR(kSet,               "设置",            "設置", "Set") \
  STR(kNextPage,          "下一页 »",        "下一頁 »", "Next »") \
  STR(kLongPressRetry,    "长按重试",        "長按重試", "Hold: Try") \
  STR(kPleaseWait,        "请稍候...",       "請稍候...", "Please wait...") \
  STR(kLoading,           "加载中...",       "載入中...", "Loading...") \
  STR(kRefreshing,        "刷新中...",       "刷新中...", "Refreshing...") \
  STR(kDownloading,       "下载中...",       "下載中...", "Downloading...") \
  STR(kError,             "错误",            "錯誤", "Error") \
  STR(kFailed,            "失败:",           "失敗:", "Failed:") \
  /* --- 设置页通用 --- */ \
  STR(kSystemSettings,    "系统设置",        "系統設置", "Settings") \
  STR(kCategoryDisplay,   "1)显示",          "1)顯示", "1)Display") \
  STR(kCategoryControls,  "2)按钮",          "2)按鈕", "2)Buttons") \
  STR(kCategorySystem,    "3)系统",          "3)系統", "3)System") \
  STR(kOn,                "已开启",          "已開啟", "On") \
  STR(kOff,               "已关闭",          "已關閉", "Off") \
  STR(kToggle,            "切换",            "切換", "Change") \
  /* --- 系统设置项名称 --- */ \
  STR(kSystemLanguage,          "系统语言",          "系統語言", "Language") \
  STR(kAutoSyncTimeOnBoot,      "开机自动同步时间",   "開機自動同步時間", "Sync time at startup") \
  STR(kWifiAlwaysReselect,      "每次都重新选择WIFI", "每次都重新選擇WIFI", "Always choose WiFi") \
  STR(kDirectTxtRead,           "直读TXT文档",       "直讀TXT文檔", "Open TXT directly") \
  STR(kSleepTimeout,            "休眠时间",          "休眠時間", "Sleep after") \
  STR(kBluetoothSettings,       "蓝牙设置",          "藍牙設置", "Bluetooth") \
  STR(kJianGuoConfig,           "坚果云配置",        "堅果雲配置", "Nutstore setup") \
  STR(kDataCapsuleConfig,       "数据胶囊配置",      "數據膠囊配置", "Data Capsule setup") \
  STR(kSdCardUpdate,            "SD卡升级",          "SD卡升級", "SD card update") \
  STR(kResetSettings,           "还原为初始设置",     "還原為初始設置", "Reset settings") \
  STR(kCheckUpdate,             "检查更新",          "檢查更新", "Check for updates") \
  STR(kClearCache,              "清理缓存",          "清理緩存", "Clear cache") \
  STR(kCustomStatusBarText,     "自定义状态栏文字",   "自定義狀態欄文字", "Custom status text") \
  STR(kEnterStatusBarText,      "输入状态栏文字",     "輸入狀態欄文字", "Enter status bar text") \
  /* --- 系统语言选项 --- */ \
  STR(kLangSimplifiedChinese,   "简体中文",          "簡體中文", "Simplified Chinese") \
  STR(kLangTraditionalChinese,  "繁体中文",          "繁體中文", "Traditional Chinese") \
  /* --- 显示设置项名称 --- */ \
  STR(kSleepScreen,             "锁屏壁纸",          "鎖屏壁紙", "Sleep screen") \
  STR(kReadingProgressSetting,  "阅读进度",          "閱讀進度", "Progress") \
  STR(kHideBatteryPercent,      "隐藏电池百分比",    "隱藏電池百分比", "Hide battery %") \
  STR(kRefreshFrequency,        "刷新频率",          "刷新頻率", "Full refresh every") \
  STR(kNeverFullRefresh,        "永不全刷",          "永不全刷", "Never full refresh") \
  STR(kButtonHints,             "按钮提示",          "按鈕提示", "Button hints") \
  STR(kFullRefreshBeforeSleep,  "关机前全刷",        "關機前全刷", "Full refresh before sleep") \
  STR(kImageQuality,            "图片质量",          "圖片質量", "Image quality") \
  STR(kIconStyle,               "图标风格",          "圖標風格", "Icon style") \
  STR(kIconSelectedStyle,       "图标选中风格",      "圖標選中風格", "Selected icon") \
  /* --- 阅读设置项名称 --- */ \
  STR(kFontSize,                "字号",              "字號", "Font size") \
  STR(kFirstLineIndent,         "首行缩进",          "首行縮進", "First-line indent") \
  STR(kLineSpacing,             "行间距",            "行間距", "Line spacing") \
  STR(kWordSpacing,             "字间距",            "字間距", "Letter spacing") \
  STR(kTopMargin,               "上边距",            "上邊距", "Top margin") \
  STR(kBottomMargin,            "下边距",            "下邊距", "Bottom margin") \
  STR(kLeftMargin,              "左边距",            "左邊距", "Left margin") \
  STR(kRightMargin,             "右边距",            "右邊距", "Right margin") \
  STR(kReadingBackground,       "阅读背景",          "閱讀背景", "Page background") \
  STR(kUnderline,               "下划线",            "下劃線", "Underline") \
  STR(kUnderlineOffset,         "下划线偏移",        "下劃線偏移", "Underline offset") \
  STR(kUnderlineStyle,          "下划线样式",        "下劃線樣式", "Underline style") \
  STR(kParagraphSpacing,        "段落间距",          "段落間距", "Paragraph spacing") \
  STR(kAlignment,               "对齐方式",          "對齊方式", "Alignment") \
  STR(kShowTime,                "显示时间",          "顯示時間", "Show time") \
  STR(kShowEpubImages,          "显示epub图片",      "顯示epub圖片", "Show EPUB images") \
  STR(kPunctWidth,              "标点宽度",          "標點寬度", "Punctuation width") \
  /* --- 按钮设置项名称 --- */ \
  STR(kSideButtonSettings,      "侧边按钮设置（仅阅读）", "側邊按鈕設置（僅閱讀）", "Side buttons (reader)") \
  STR(kLongPressChapterSkip,    "长按左右键跳章节",   "長按左右鍵跳章節", "Hold L/R: skip chapter") \
  STR(kShortPowerButton,        "短按电源键",        "短按電源鍵", "Power button tap") \
  STR(kLongPressBoot,           "长按开机",          "長按開機", "Hold to power on") \
  STR(kLongPressConfirmMenu,    "长按确认键打开菜单", "長按確認鍵打開菜單", "Hold OK for menu") \
  /* --- 枚举值翻译 --- */ \
  STR(kValDefaultBlack,         "默认黑",            "默認黑", "Default black") \
  STR(kValDefaultWhite,         "默认白",            "默認白", "Default white") \
  STR(kValTransparentWallpaper, "透明壁纸",          "透明壁紙", "Clear wallpaper") \
  STR(kValCustomBMP,            "自定义BMP",         "自定義BMP", "Custom BMP") \
  STR(kValCustomImage,          "自定义图片",        "自定義圖片", "Custom image") \
  STR(kValTransparentOverlay,   "透明叠加",          "透明疊加", "Clear overlay") \
  STR(kValNone,                 "无",                "無", "None") \
  STR(kValNoProgress,           "不显示进度",        "不顯示進度", "No progress") \
  STR(kValFullWithPercent,      "完整+百分比",       "完整+百分比", "Full + percent") \
  STR(kValFullWithBookBar,      "完整+进度条",       "完整+進度條", "Full + book bar") \
  STR(kValOnlyBookBar,          "仅进度条",          "僅進度條", "Book bar only") \
  STR(kValFullWithChapterBar,   "完整+章节条",       "完整+章節條", "Full + chapter bar") \
  STR(kValNever,                "从不",              "從不", "Never") \
  STR(kValInReader,             "仅阅读",            "僅閱讀", "In reader") \
  STR(kValAlways,               "总是",              "總是", "Always") \
  STR(kValFast,                 "快速",              "快速", "Fast") \
  STR(kValNormal,               "正常",              "正常", "Normal") \
  STR(kValHD,                   "高清",              "高清", "HD") \
  STR(kValStyle1,               "风格一",            "風格一", "Style 1") \
  STR(kValStyle2,               "风格二",            "風格二", "Style 2") \
  STR(kValStyle3,               "风格三",            "風格三", "Style 3") \
  STR(kValCornersOnly,          "仅四角",            "僅四角", "Corners") \
  STR(kValGrayBgOnly,           "仅灰色背景",        "僅灰色背景", "Gray fill") \
  STR(kValDashedBorderOnly,     "仅虚线边框",        "僅虛線邊框", "Dashed border") \
  STR(kValSolidBorderOnly,      "仅实线边框",        "僅實線邊框", "Solid border") \
  STR(kValCornersAndGrayBg,     "四角+灰色背景",     "四角+灰色背景", "Corners + gray") \
  STR(kValSmall,                "小",                "小", "Small") \
  STR(kValMedium,               "中",                "中", "Medium") \
  STR(kValLarge,                "大",                "大", "Large") \
  STR(kValSolidLine,            "实线",              "實線", "Solid") \
  STR(kValShortDash,            "短虚线",            "短虛線", "Short dash") \
  STR(kValMediumDash,           "中虚线",            "中虛線", "Medium dash") \
  STR(kValLongDash,             "长虚线",            "長虛線", "Long dash") \
  STR(kValDotLine,              "点线",              "點線", "Dotted") \
  STR(kValJustify,              "两边对齐",          "兩邊對齊", "Justify") \
  STR(kValLeftAlign,            "左对齐",            "左對齊", "Left") \
  STR(kValCenterAlign,          "居中",              "居中", "Center") \
  STR(kValRightAlign,           "右对齐",            "右對齊", "Right") \
  STR(kValBookStyle,            "书本样式",          "書本樣式", "Book style") \
  STR(kValCompact,              "紧凑",              "緊湊", "Compact") \
  STR(kValStandard,             "标准",              "標準", "Standard") \
  STR(kValUpAndDown,            "上, 下",            "上, 下", "Up, Down") \
  STR(kValDownAndUp,            "下, 上",            "下, 上", "Down, Up") \
  STR(kValIgnore,               "忽略",              "忽略", "Ignore") \
  STR(kValSleep,                "休眠",              "休眠", "Sleep") \
  STR(kValPageTurn,             "翻页",              "翻頁", "Turn page") \
  STR(kValFullRefresh,          "全刷",              "全刷", "Full refresh") \
  STR(kValConfirm,              "确认",              "確認", "OK") \
  STR(kVal1Min,                 "1分钟",             "1分鐘", "1 min") \
  STR(kVal5Min,                 "5分钟",             "5分鐘", "5 min") \
  STR(kVal10Min,                "10分钟",            "10分鐘", "10 min") \
  STR(kVal15Min,                "15分钟",            "15分鐘", "15 min") \
  STR(kVal30Min,                "30分钟",            "30分鐘", "30 min") \
  STR(kValPagesFullRefresh,     "页全刷",            "頁全刷", " pages") \
  STR(kValTimes,                "倍",                "倍", "x") \
  /* --- 蓝牙设置 --- */ \
  STR(kBluetoothTitle,          "蓝牙翻页器",        "藍牙翻頁器", "Bluetooth Remote") \
  STR(kScanBluetooth,           "扫描蓝牙设备",      "掃描藍牙設備", "Scan for devices") \
  STR(kScanningPleaseWait,      "正在搜索附近的翻页器...", "正在搜索附近的翻頁器...", "Looking for page turners...") \
  STR(kFoundDevices,            "已发现 %zu 个设备",  "已發現 %zu 個設備", "Found: %zu") \
  STR(kScanningDevices,         "扫描中 - %zu个设备", "掃描中 - %zu個設備", "Scanning - %zu found") \
  STR(kTotalDevices,            "共%zu个设备",        "共%zu個設備", "Devices: %zu") \
  STR(kConnected,               "- 已连接: %s",       "- 已連接: %s", "- Connected: %s") \
  STR(kScanningBluetooth,       "正在扫描蓝牙设备...", "正在掃描藍牙設備...", "Scanning for devices...") \
  STR(kNoBluetoothFound,        "未发现蓝牙设备",     "未發現藍牙設備", "No Bluetooth devices found") \
  STR(kPressConfirmRescan,      "按确认键重新扫描",   "按確認鍵重新掃描", "Press OK to scan again") \
  STR(kConnecting,              "连接中...",          "連接中...", "Connecting...") \
  STR(kConnectSuccess,          "连接成功!",          "連接成功!", "Connected!") \
  STR(kDeviceLabel,             "设备: ",            "設備: ", "Device: ") \
  STR(kNowCanUseBT,             "现在可以使用蓝牙翻页了", "現在可以使用藍牙翻頁了", "You can now turn pages by Bluetooth") \
  STR(kConnectFailed,           "连接失败",          "連接失敗", "Connection failed") \
  STR(kUnknownError,            "未知错误",          "未知錯誤", "Unknown error") \
  STR(kPressAnyKeyBack,         "按任意键返回",       "按任意鍵返回", "Press any button to go back") \
  STR(kEnabled,                 "已启用 (%zu 个已连接)", "已啟用 (%zu 個已連接)", "On (%zu connected)") \
  STR(kDisabled,                "[已禁用]",          "[已禁用]", "[Off]") \
  STR(kBluetoothError,          "蓝牙错误",          "藍牙錯誤", "Bluetooth error") \
  STR(kDisableBluetooth,        "禁用蓝牙",          "禁用藍牙", "Turn off Bluetooth") \
  STR(kEnableBluetooth,         "启用蓝牙",          "啟用藍牙", "Turn on Bluetooth") \
  STR(kScanDevices,             "扫描设备",          "掃描設備", "Scan for devices") \
  STR(kKeyMapping,              "按键映射",          "按鍵映射", "Button mapping") \
  STR(kBtnBack,                 "返回",              "返回", "Back") \
  STR(kBtnConfirm,              "确认",              "確認", "OK") \
  STR(kBtnLeftArrow,            "左←",               "左←", "Left←") \
  STR(kBtnRightArrow,           "右→",               "右→", "Right→") \
  STR(kBtnUpArrow,              "上↑",               "上↑", "Up↑") \
  STR(kBtnDownArrow,            "下↓",               "下↓", "Down↓") \
  STR(kBtnPrevPage,             "上一页 ↑",          "上一頁 ↑", "Previous page ↑") \
  STR(kBtnNextPage,             "下一页 ↓",          "下一頁 ↓", "Next page ↓") \
  STR(kBtnLeft,                 "左 ←",              "左 ←", "Left ←") \
  STR(kBtnRight,                "右 →",              "右 →", "Right →") \
  STR(kClearMapping,            "清除映射",          "清除映射", "Clear mapping") \
  STR(kBTKeyMappingTitle,       "蓝牙按键映射",      "藍牙按鍵映射", "Bluetooth Buttons") \
  STR(kUnmapped,                "未映射",            "未映射", "Not mapped") \
  STR(kKeyMapped,               "按键%d: 0x%02X → %s", "按鍵%d: 0x%02X → %s", "Button %d: 0x%02X → %s") \
  STR(kKeyNotSet,               "按键%d: [未设置]",   "按鍵%d: [未設置]", "Button %d: [Not set]") \
  STR(kLearnKey,                "学习按键",          "學習按鍵", "Learn Button") \
  STR(kConfigKey,               "配置按键 %d",       "配置按鍵 %d", "Set up button %d") \
  STR(kBTNotEnabled,            "未启用蓝牙",        "未啟用藍牙", "Bluetooth is off") \
  STR(kBTNotConnected,          "未连接蓝牙设备",    "未連接藍牙設備", "No Bluetooth device connected") \
  STR(kPleaseConnectFirst,      "请先连接设备",      "請先連接設備", "Connect a device first") \
  STR(kPressBTKey,              "请按下蓝牙设备上的按键", "請按下藍牙設備上的按鍵", "Press a button on the device") \
  STR(kConnectedCanLearn,       "(已连接设备可进行学习)", "(已連接設備可進行學習)", "(Device connected, ready to learn)") \
  STR(kSelectFunction,          "选择功能",          "選擇功能", "Choose Action") \
  STR(kKeyCaptured,             "按键%d: 捕获到 0x%02X", "按鍵%d: 捕獲到 0x%02X", "Button %d: captured 0x%02X") \
  STR(kMapTo,                   "映射到:",           "映射到:", "Map to:") \
  /* --- OTA升级 --- */ \
  STR(kSystemUpgrade,           "系统升级",          "系統升級", "System Update") \
  STR(kCheckingUpdate,          "正在检查更新...",   "正在檢查更新...", "Checking for updates...") \
  STR(kAlreadyLatest,           "当前已是最新版本",  "當前已是最新版本", "You're up to date") \
  STR(kVersionNumber,           "版本号: ",          "版本號: ", "Version: ") \
  STR(kLatestVersion,           "最新版本: ",        "最新版本: ", "Latest version: ") \
  STR(kCurrentVersion,          "当前版本: ",        "當前版本: ", "Current version: ") \
  STR(kCheckFailed,             "检查更新失败",      "檢查更新失敗", "Update check failed") \
  STR(kDownloadingFirmware,     "正在下载固件...",   "正在下載固件...", "Downloading firmware...") \
  STR(kDownloadFailed,          "下载失败",          "下載失敗", "Download failed") \
  STR(kVerifyingFirmware,       "正在校验固件...",   "正在校驗固件...", "Verifying firmware...") \
  STR(kVerifyFailed,            "固件校验失败",      "固件校驗失敗", "Firmware check failed") \
  STR(kFirmwareIncomplete,      "下载的固件不完整，请重新下载", "下載的固件不完整，請重新下載", "Incomplete file, download again") \
  STR(kFirmwareVerifyPass,      "固件下载完成，校验通过", "固件下載完成，校驗通過", "Firmware downloaded and verified") \
  STR(kUpgradeTakesTime,        "本次升级需要1分钟左右", "本次升級需要1分鐘左右", "The update takes about 1 minute") \
  STR(kUpgradeNoResponse,       "升级过程界面可能没有响应", "升級過程界面可能沒有響應", "The screen may stop responding") \
  STR(kDoNotOperate,            "请勿进行其他操作", "請勿進行其他操作", "Please don't press any buttons") \
  STR(kPressConfirmToFlash,     "  按确认键开始刷机  ", "  按確認鍵開始刷機  ", " Press OK to install ") \
  STR(kInstallingFirmware,      "固件刷入中...",      "固件刷入中...", "Installing firmware...") \
  STR(kInstallSuccess,          "固件安装成功！",    "固件安裝成功！", "Firmware installed!") \
  STR(kInstallFailed,           "升级失败",          "升級失敗", "Update failed") \
  /* --- 清除缓存 --- */ \
  STR(kClearCacheTitle,         "清除缓存",          "清除緩存", "Clear Cache") \
  STR(kClearCacheDesc1,         "这将清除所有缓存的书籍数据。", "這將清除所有緩存的書籍數據。", "This clears all cached book data.") \
  STR(kClearCacheDesc2,         "所有阅读进度将丢失！", "所有閱讀進度將丟失！", "All reading progress will be lost!") \
  STR(kClearCacheDesc3,         "书籍需要重新索引",  "書籍需要重新索引", "Books must be indexed again") \
  STR(kClearCacheDesc4,         "才能再次打开。",    "才能再次打開。", "before you can open them.") \
  STR(kClearingCache,           "缓存清除中...",     "緩存清除中...", "Clearing cache...") \
  STR(kCacheCleared,            "缓存已清除",        "緩存已清除", "Cache cleared") \
  STR(kCacheClearFailed,        "缓存清除失败",      "緩存清除失敗", "Could not clear cache") \
  STR(kItemsCleared,           " 项已清除",          " 項已清除", " items cleared") \
  STR(kItemsClearFailed,       " 项清除失败",        " 項清除失敗", " failed") \
  STR(kCheckSerialOutput,      "请检查串口输出以获取详细信息", "請檢查串口輸出以獲取詳細信息", "See serial output for details") \
  /* --- 还原设置 --- */ \
  STR(kResetSettingsTitle,      "还原为初始设置",    "還原為初始設置", "Reset Settings") \
  STR(kResetSettingsDesc,       "这将还原所有配置项为出厂默认值。", "這將還原所有配置項為出廠默認值。", "Restores all factory defaults,") \
  STR(kResetSettingsDetails,   "包括阅读样式、字距、行距、边距等。", "包括閱讀樣式、字距、行距、邊距等。", "including text style and margins.") \
  STR(kResetSettingsWarn,       "账号密码信息不受影响。", "賬號密碼信息不受影響。", "Accounts and passwords are kept.") \
  STR(kResetting,               "正在还原...",       "正在還原...", "Resetting...") \
  STR(kResetSuccess,            "已还原为初始设置",  "已還原為初始設置", "Settings reset") \
  STR(kRebootToApply,           "重启后所有设置将生效。", "重啟後所有設置將生效。", "Restart to apply all settings.") \
  STR(kConfirmReset,            "确认还原",          "確認還原", "Reset") \
  /* --- 主页/文件管理 --- */ \
  STR(kNoReadingHistory,        "暂无阅读记录",      "暫無閱讀記錄", "No reading history") \
  STR(kBookTitle,               "书籍名称",          "書籍名稱", "Title") \
  STR(kBookAuthor,              "书籍作者",          "書籍作者", "Author") \
  STR(kReadingProgressLabel,    "阅读进度",          "閱讀進度", "Progress") \
  STR(kReadingStats,            "阅读统计",          "閱讀統計", "Reading stats") \
  STR(kTotalReadingTime,        "累计阅读时长",      "累計閱讀時長", "Total time") \
  STR(kLastReadingTime,         "上次阅读时长",      "上次閱讀時長", "Last session") \
  STR(kBluetoothDisconnected,   "蓝牙已断开",        "藍牙已斷開", "Bluetooth disconnected") \
  /* --- 键盘输入 --- */ \
  STR(kEnterText,               "输入文字",          "輸入文字", "Enter Text") \
  STR(kConnectWifi,             "连接wifi:",         "連接wifi:", "Connect to WiFi:") \
  STR(kOrScanQRCode,            "或扫描二维码连接wifi.", "或掃描二維碼連接wifi.", "or scan the QR code to connect.") \
  STR(kOpenInBrowser,           "在您的浏览器中打开此 URL", "在您的瀏覽器中打開此 URL", "Open this URL in your browser") \
  STR(kOrScanQR,                "或使用手机扫描二维码：", "或使用手機掃描二維碼：", "or scan with your phone:") \
  /* --- 浏览器 --- */ \
  STR(kDataCapsule,             "数据胶囊",          "數據膠囊", "Data Capsule") \
  STR(kPleaseConfigUserPass,    "请先配置用户名/密码", "請先配置用戶名/密碼", "Set username/password first") \
  STR(kUserPassError,           "用户名或密码错误",  "用戶名或密碼錯誤", "Wrong username or password") \
  STR(kAccessDenied,            "访问被拒绝，请检查用户名或密码是否正确", "訪問被拒絕，請檢查用戶名或密碼是否正確", "Access denied, check your login") \
  STR(kWebdavPathNotExist,      "WebDAV路径不存在",  "WebDAV路徑不存在", "WebDAV path not found") \
  STR(kNetworkConnectFailed,    "网络连接失败",      "網絡連接失敗", "Network connection failed") \
  STR(kConnectingTo,            "正在连接 ",         "正在連接 ", "Connecting to ") \
  /* --- 阅读器 --- */ \
  STR(kBookmarkAdded,           "书签已添加",        "書籤已添加", "Bookmark added") \
  STR(kBookmarkRemoved,         "书签已移除",        "書籤已移除", "Bookmark removed") \
  STR(kEnterBookmarkNote,       "输入书签备注",      "輸入書籤備註", "Enter bookmark note") \
  STR(kChapterSelection,        "章节选择",          "章節選擇", "Chapters") \
  STR(kReaderMenu,              "阅读菜单",          "閱讀菜單", "Reader Menu") \
  /* --- X3 晃动/敲击 --- */ \
  STR(kTiltEventSwitch,         "晃动事件开关",      "晃動事件開關", "Tilt gestures") \
  STR(kTiltScope,               "晃动生效范围",      "晃動生效範圍", "Tilt works in") \
  STR(kTiltScopeReaderOnly,     "仅阅读生效",        "僅閱讀生效", "Reader only") \
  STR(kTiltScopeGlobal,         "全局生效",          "全局生效", "Everywhere") \
  STR(kAutoRotate,              "自动旋转屏幕",      "自動旋轉屏幕", "Auto-rotate screen") \
  STR(kLandscapeDualPage,       "横屏双分页",        "橫屏雙分頁", "Two pages in landscape") \
  STR(kTapPageTurn,             "敲击翻页",          "敲擊翻頁", "Tap to turn page") \
  STR(kTapAction,               "敲击动作",          "敲擊動作", "Tap action") \
  STR(kTapPrevPage,             "上一页",            "上一頁", "Previous page") \
  STR(kTapNextPage,             "下一页",            "下一頁", "Next page") \
  STR(kTapThreshold,            "敲击灵敏度",        "敲擊靈敏度", "Tap sensitivity") \
  STR(kTapSensLow,              "低(0.35g)",         "低(0.35g)", "Low (0.35g)") \
  STR(kTapSensMedLow,           "中低(0.25g)",       "中低(0.25g)", "Med-low (0.25g)") \
  STR(kTapSensMed,              "中(0.18g)",         "中(0.18g)", "Medium (0.18g)") \
  STR(kTapSensMedHigh,          "中高(0.12g)",       "中高(0.12g)", "Med-high (0.12g)") \
  STR(kTapSensHigh,             "高(0.08g)",         "高(0.08g)", "High (0.08g)") \
  STR(kTapCooldown,             "敲击冷却时间",      "敲擊冷卻時間", "Tap cooldown") \
  STR(kTapCd300,                "300ms",             "300ms", "300ms") \
  STR(kTapCd400,                "400ms",             "400ms", "400ms") \
  STR(kTapCd600,                "600ms",             "600ms", "600ms") \
  STR(kTapCd800,                "800ms",             "800ms", "800ms") \
  STR(kTapCd1000,               "1000ms",            "1000ms", "1000ms") \
  /* --- 坚果云同步 --- */ \
  STR(kJianGuoSyncTitle,        "坚果云同步",        "堅果雲同步", "Nutstore Sync") \
  STR(kJianGuoAccount,          "坚果云账号",        "堅果雲賬號", "Nutstore account") \
  STR(kJianGuoAppPassword,      "坚果云应用密码",    "堅果雲應用密碼", "Nutstore app password") \
  STR(kJianGuoReadFolder,       "坚果云读取目录",    "堅果雲讀取目錄", "Nutstore book folder") \
  /* --- 数据胶囊设置 --- */ \
  STR(kDataCapsuleUsername,     "数据胶囊用户名",    "數據膠囊用戶名", "Data Capsule username") \
  STR(kDataCapsulePassword,     "数据胶囊密码",      "數據膠囊密碼", "Data Capsule password") \
  STR(kNotConfigured,          "[未配置]",          "[未配置]", "[Not set up]") \
  STR(kConfigured,             "[已配置]",          "[已配置]", "[Set up]") \
  STR(kAppPassword,            "应用密码",          "應用密碼", "App password") \
  STR(kEnterJianGuoAccount,    "输入坚果云账号",     "輸入堅果雲賬號", "Enter Nutstore account") \
  STR(kEnterAppPassword,       "输入应用密码",       "輸入應用密碼", "Enter app password") \
  STR(kDataCapsuleUsername2,   "用户名",            "用戶名", "Username") \
  STR(kPassword,               "密码",              "密碼", "Password") \
  STR(kWebdavUrl,              "WebDAV地址",        "WebDAV地址", "WebDAV URL") \
  STR(kEnterUsername,          "输入用户名",        "輸入用戶名", "Enter username") \
  STR(kEnterPassword,          "输入密码",          "輸入密碼", "Enter password") \
  STR(kEnterWebdavUrl,         "输入WebDAV地址",    "輸入WebDAV地址", "Enter WebDAV URL") \
  STR(kNotSet,                 "[未设置]",          "[未設置]", "[Not set]") \
  STR(kHasBeenSet,             "[已设置]",          "[已設置]", "[Set]") \
  STR(kDefault,                "[默认]",            "[默認]", "[Default]") \
  STR(kCustom,                 "[自定义]",          "[自定義]", "[Custom]") \
  STR(kPleaseSetCredentials,   "[请先设置凭据]",     "[請先設置憑據]", "[Set login first]") \
  STR(kLoadingFontPleaseWait,  "正在加载字体，请稍候...", "正在載入字體，請稍候...", "Loading font, please wait...") \
  STR(kSelectFont,             "选择字体",          "選擇字體", "Select Font") \
  STR(kPleaseVisit,            "请访问",            "請訪問", "Please visit") \
  STR(kGenerateEpdFont,        "生成.epdfont格式的字体", "生成.epdfont格式的字體", "to create an .epdfont font, then") \
  STR(kCopyToFontsDir,         "拷贝到内存卡/fonts目录下", "拷貝到內存卡/fonts目錄下", "copy it to /fonts on the SD card") \
  STR(kConfirmShort,           "确定",              "確定", "OK") \
  STR(kConfigCalibreOpds,      "配置calibre的OPDS服务器地址和认证信息", "配置calibre的OPDS服務器地址和認證信息", "Set Calibre OPDS server and login") \
  STR(kCompleted,             "已完成",            "已完成", "Done") \
  /* --- WiFi --- */ \
  STR(kSelectWifi,              "选择WiFi网络",      "選擇WiFi網絡", "Select WiFi Network") \
  STR(kScanningWifi,            "正在扫描WiFi...",   "正在掃描WiFi...", "Scanning for WiFi...") \
  STR(kNoWifiFound,             "未找到WiFi网络",    "未找到WiFi網絡", "No WiFi networks found") \
  STR(kEnterWifiPassword,       "输入WiFi密码",      "輸入WiFi密碼", "Enter WiFi password") \
  STR(kWifiConnecting,          "正在连接WiFi...",   "正在連接WiFi...", "Connecting to WiFi...") \
  STR(kWifiConnectSuccess,      "WiFi连接成功",      "WiFi連接成功", "WiFi connected") \
  STR(kWifiConnectFailed,       "WiFi连接失败",      "WiFi連接失敗", "WiFi connection failed") \
  /* --- 其他 --- */ \
  STR(kFontSelection,           "字体选择",          "字體選擇", "Select Font") \
  STR(kKOReaderSync,            "KOReader 同步",     "KOReader 同步", "KOReader Sync") \
  STR(kOPDSBrowser,             "OPDS 浏览器",       "OPDS 瀏覽器", "OPDS") \
  STR(kCheckForUpdates,         "检查更新",          "檢查更新", "Check for updates") \
  STR(kRemapFrontButtons,       "重新映射前置按键",    "重新映射前置按鍵", "Remap front buttons") \
  STR(kPressFrontBtnForRole,    "请为每个功能按下前置按键", "請為每個功能按下前置按鍵", "Press a front button for each action") \
  STR(kUnassigned,              "未分配",              "未分配", "Unassigned") \
  STR(kAlreadyAssigned,         "已分配",              "已分配", "Already assigned") \
  STR(kSideBtnUpReset,          "上侧键: 恢复默认布局", "上側鍵: 恢復默認佈局", "Upper side button: reset layout") \
  STR(kSideBtnDownCancel,       "下侧键: 取消重映射",   "下側鍵: 取消重映射", "Lower side button: cancel") \
  STR(kBtn1st,                  "第1个按键",           "第1個按鍵", "1st button") \
  STR(kBtn2nd,                  "第2个按键",           "第2個按鍵", "2nd button") \
  STR(kBtn3rd,                  "第3个按键",           "第3個按鍵", "3rd button") \
  STR(kBtn4th,                  "第4个按键",           "第4個按鍵", "4th button") \
  STR(kUnknown,                 "未知",                "未知", "Unknown") \
  /* --- 主页菜单 --- */ \
  STR(kFileManager,             "文件管理",            "文件管理", "Library") \
  STR(kReadingHistory,          "阅读历史",            "閱讀歷史", "History") \
  STR(kJianGuoDisk,             "坚果云盘",            "堅果雲盤", "Nutstore") \
  STR(kBookmarkNotes,           "书签笔记",            "書籤筆記", "Bookmarks") \
  STR(kNetworkManage,           "网络管理",            "網絡管理", "Transfer") \
  /* --- 内存警告 --- */ \
  STR(kMemLowWarning,           "设备内存不足，可能连接过网络或蓝牙", "設備內存不足，可能連接過網絡或藍牙", "Low memory after WiFi/Bluetooth use") \
  STR(kMemLowReboot,            "是否立即重启恢复？",      "是否立即重啟恢復？", "Restart now to free it up?") \
  STR(kRebootNow,               "[立即重启]",             "[立即重啟]", "[Restart now]") \
  /* --- 数字选择 --- */ \
  STR(kNumberSelectionTitle,    "数值选择",          "數值選擇", "Select Value") \
  /* --- 阅读器弹出提示 --- */ \
  STR(kGlobalNextPageModeOn,    "已进入全局下一页模式", "已進入全局下一頁模式", "All buttons turn to next page: on") \
  STR(kGlobalNextPageModeOff,   "已退出全局下一页模式", "已退出全局下一頁模式", "All buttons turn to next page: off") \
  STR(kBTDeviceConnected,      "蓝牙设备已连接",     "藍牙設備已連接", "Bluetooth device connected") \
  STR(kBTConnectingEllipsis,   "连接蓝牙中...",      "連接藍牙中...", "Connecting to Bluetooth...") \
  STR(kBTConnected,            "蓝牙已连接",         "藍牙已連接", "Bluetooth connected") \
  STR(kBTConnectFailed,        "蓝牙连接失败",       "藍牙連接失敗", "Bluetooth connection failed") \
  STR(kBTClosed,               "蓝牙已关闭",         "藍牙已關閉", "Bluetooth turned off") \
  STR(kBTError,                "蓝牙操作异常",       "藍牙操作異常", "Bluetooth error") \
  STR(kAutoPageTurnOn,         "自动翻页已开启",     "自動翻頁已開啟", "Auto page turn on") \
  STR(kAutoPageTurnOff,        "自动翻页已关闭",     "自動翻頁已關閉", "Auto page turn off") \
  STR(kAntiAliasingOn,         "抗锯齿已开启",       "抗鋸齒已開啟", "Anti-aliasing on") \
  STR(kAntiAliasingOff,        "抗锯齿已关闭",       "抗鋸齒已關閉", "Anti-aliasing off") \
  STR(kDarkModeOn,             "暗黑模式已开启",     "暗黑模式已開啟", "Dark mode on") \
  STR(kDarkModeOff,            "暗黑模式已关闭",     "暗黑模式已關閉", "Dark mode off") \
  STR(kTiltPageTurnOn,         "晃动翻页已开启",     "晃動翻頁已開啟", "Tilt page turn on") \
  STR(kTiltPageTurnOff,        "晃动翻页已关闭",     "晃動翻頁已關閉", "Tilt page turn off") \
  STR(kSwitchToPortrait,       "切换为按钮在下侧竖屏", "切換為按鈕在下側豎屏", "Portrait, buttons at bottom") \
  STR(kSwitchToLandscape,      "切换为按钮在右侧横屏", "切換為按鈕在右側橫屏", "Landscape, buttons on right") \
  STR(kTxtSyncNotSupported,    "TXT暂不支持同步",    "TXT暫不支持同步", "Sync isn't supported for TXT") \
  /* --- SD卡升级 --- */ \
  STR(kSdCardUpdateTitle,       "SD卡更新",           "SD卡更新", "SD Card Update") \
  STR(kCheckingSdCard,         "检查SD卡...",        "檢查SD卡...", "Checking SD card...") \
  STR(kNoUpdateFileFound,      "未找到更新文件",     "未找到更新文件", "No update file found") \
  STR(kPutFirmwareIn,          "请将 firmware.bin 放入", "請將 firmware.bin 放入", "Put firmware.bin in the") \
  STR(kSdCardUpdateDir,        "SD卡 /update/ 目录", "SD卡 /update/ 目錄", "/update/ folder on the SD card") \
  STR(kUpdateFileFound,        "发现更新文件",       "發現更新文件", "Update file found") \
  STR(kFileSize,               "大小: ",             "大小: ", "Size: ") \
  STR(kDoNotPowerOff,          "刷写过程中请勿断电!", "刷寫過程中請勿斷電!", "Don't power off while installing!") \
  STR(kStartFlashing,          "开始刷写",           "開始刷寫", "Install") \
  STR(kPreparingUpdate,        "正在准备更新...",     "正在準備更新...", "Preparing update...") \
  STR(kUpdateFailed,           "更新失败",           "更新失敗", "Update failed") \
  STR(kAutoUpdateAfterReboot,  "重启后自动完成更新", "重啟後自動完成更新", "Update will finish after restart") \
  /* --- OTA在线升级（剩余） --- */ \
  STR(kUpgradingFirmware,      "正在升级固件，请勿关机或操作设备...", "正在升級固件，請勿關機或操作設備...", "Updating, don't power off or touch...") \
  STR(kInsufficientMemory,     "可用内存不足(",       "可用內存不足(", "Low memory (") \
  STR(kPleaseRebootAndSdUpdate, ")，请重启后点击SD卡升级", ")，請重啟後點擊SD卡升級", "). Restart, use SD update") \
  STR(kNetworkRequestFailed,   "网络请求失败",       "網絡請求失敗", "Network request failed") \
  STR(kVersionParseFailed,     "版本信息解析失败",   "版本信息解析失敗", "Could not read version info") \
  STR(kWifiDisconnected,       "WiFi连接已断开",     "WiFi連接已斷開", "WiFi disconnected") \
  STR(kFileWriteFailed,        "文件写入失败",       "文件寫入失敗", "Could not write file") \
  STR(kFlashingError,          "刷机过程出错",       "刷機過程出錯", "Error while installing") \
  STR(kUpgradeComplete,        "升级完成",           "升級完成", "Update complete") \
  /* --- 浏览器（坚果云/数据胶囊） --- */ \
  STR(kCheckWifi,              "检查WiFi...",        "檢查WiFi...", "Checking WiFi...") \
  STR(kJianGuo,                "坚果云",             "堅果雲", "Nutstore") \
  STR(kRetry,                  "重试",               "重試", "Retry") \
  STR(kDownloadFailedShort,    "下载失败",           "下載失敗", "Download failed") \
  /* --- 网络功能 --- */ \
  STR(kFileTransfer,           "文件传输",           "文件傳輸", "File Transfer") \
  STR(kWifiName,               "wifi名称: ",         "wifi名稱: ", "WiFi name: ") \
  STR(kConnectPhoneToHotspot,  "打开手机wifi连接到CrossLink热点", "打開手機wifi連接到CrossLink熱點", "Join the CrossLink hotspot by phone") \
  STR(kOrScanQRConnectHotspot, "或扫描二维码连接到CrossLink热点", "或掃描二維碼連接到CrossLink熱點", "or scan the QR code to join it") \
  STR(kOpenInPhoneBrowser,     "用手机浏览器打开以下地址：", "用手機瀏覽器打開以下地址：", "Open this address on your phone:") \
  STR(kOrScanQRFileManager,    "或扫描二维码打开文件管理页面", "或掃描二維碼打開文件管理頁面", "or scan to open the file manager") \
  STR(kWifiFunctionSettings,   "wifi功能设置",       "wifi功能設置", "WiFi Transfer") \
  STR(kHowToConnect,           "你想如何连接?",      "你想如何連接?", "How do you want to connect?") \
  STR(kMode1,                  "1） 手机连接到设备传书（推荐）", "1） 手機連接到設備傳書（推薦）", "1) Phone to device (recommended)") \
  STR(kMode2,                  "2） 设备连接到WiFi传书", "2） 設備連接到WiFi傳書", "2) Device to WiFi network") \
  STR(kMode3,                  "3） 使用Calibre无线设备传输", "3） 使用Calibre無線設備傳輸", "3) Calibre wireless device") \
  STR(kContinue,               "继续",               "繼續", "Next") \
  STR(kLeftArrow,              "向左",               "向左", "Left") \
  STR(kRightArrow,             "向右",               "向右", "Right") \
  /* --- 关机/休眠 --- */ \
  STR(kShuttingDown,           "关机中",             "關機中", "Shutting down") \
  STR(kSleeping,               "已休眠",             "已休眠", "Sleeping") \
  STR(kPoweredOff,             "已关机",             "已關機", "Powered off") \
  /* --- 阅读统计时间单位 --- */ \
  STR(kDayUnit,                "天",                 "天", "d ") \
  STR(kHourUnit,               "小时",               "小時", "h ") \
  STR(kMinuteUnit,             "分钟",               "分鐘", "min") \
  STR(kSecondUnit,             "秒",                 "秒", "s") \
  STR(kZeroMinutes,            "0分钟",              "0分鐘", "0min") \
  /* --- 翻页状态提示 --- */ \
  STR(kHalfScreenPaging,       "半屏翻页中↓",        "半屏翻頁中↓", "Half-page turning↓") \
  STR(kAutoPaging,             "自动翻页中↓",        "自動翻頁中↓", "Auto page turning↓") \
  /* --- 主页格言 --- */ \
  STR(kQuote1,  "世上无难事，只怕有心人。", "世上無難事，只怕有心人。", "Where there's a will, there's a way.") \
  STR(kQuote2,  "学而不厌，诲人不倦。",     "學而不厭，誨人不倦。", "Never tire of learning or teaching.") \
  STR(kQuote3,  "天道酬勤，厚德载物。",     "天道酬勤，厚德載物。", "Hard work is rewarded.") \
  STR(kQuote4,  "宁静致远，淡泊明志。",     "寧靜致遠，淡泊明志。", "Still waters run deep.") \
  STR(kQuote5,  "知行合一，止于至善。",     "知行合一，止於至善。", "Unite knowledge and action.") \
  STR(kQuote6,  "锲而不舍，金石可镂。",     "鍥而不捨，金石可鏤。", "Persistence can carve stone.") \
  STR(kQuote7,  "海纳百川，有容乃大。",     "海納百川，有容乃大。", "The sea welcomes every river.") \
  STR(kQuote8,  "敏而好学，不耻下问。",     "敏而好學，不恥下問。", "Never be ashamed to ask.") \
  STR(kQuote9,  "温故知新，可以为师。",     "溫故知新，可以為師。", "Review the old, learn the new.") \
  STR(kQuote10, "己所不欲，勿施于人。",     "己所不欲，勿施於人。", "Treat others as you'd be treated.") \
  STR(kQuote11, "三人行，必有我师。",       "三人行，必有我師。", "Everyone has something to teach.") \
  STR(kQuote12, "读书破万卷，下笔如有神。", "讀書破萬卷，下筆如有神。", "Read widely and write freely.") \
  STR(kQuote13, "欲穷千里目，更上一层楼。", "欲窮千里目，更上一層樓。", "Climb higher to see farther.") \
  STR(kQuote14, "会当凌绝顶，一览众山小。", "會當凌絕頂，一覽眾山小。", "From the summit, all hills are small.") \
  STR(kQuote15, "少壮不努力，老大徒伤悲。", "少壯不努力，老大徒傷悲。", "Make the most of your youth.") \
  /* --- 向上/向下(完整) --- */ \
  STR(kMoveUp,                 "向上",                "向上", "Up") \
  STR(kMoveDown,               "向下",                "向下", "Down")

// ═══════════════════════════════════════════════════════════════
//  自动生成枚举
// ═══════════════════════════════════════════════════════════════
enum class Str : uint16_t {
  #define STR(key, zh_cn, zh_tw, en) key,
  STR_TABLE
  #undef STR
  COUNT
};

// ═══════════════════════════════════════════════════════════════
//  自动生成字符串数组
// ═══════════════════════════════════════════════════════════════
inline constexpr const char* STRINGS_ZH_CN[] = {
  #define STR(key, zh_cn, zh_tw, en) zh_cn,
  STR_TABLE
  #undef STR
};

inline constexpr const char* STRINGS_ZH_TW[] = {
  #define STR(key, zh_cn, zh_tw, en) zh_tw,
  STR_TABLE
  #undef STR
};

inline constexpr const char* STRINGS_EN[] = {
  #define STR(key, zh_cn, zh_tw, en) en,
  STR_TABLE
  #undef STR
};

// 编译期检查：枚举与三个字符串数组必须一一对应
constexpr size_t STR_COUNT = static_cast<size_t>(Str::COUNT);
static_assert(sizeof(STRINGS_ZH_CN) / sizeof(STRINGS_ZH_CN[0]) == STR_COUNT, "STRINGS_ZH_CN out of sync with Str");
static_assert(sizeof(STRINGS_ZH_TW) / sizeof(STRINGS_ZH_TW[0]) == STR_COUNT, "STRINGS_ZH_TW out of sync with Str");
static_assert(sizeof(STRINGS_EN) / sizeof(STRINGS_EN[0]) == STR_COUNT, "STRINGS_EN out of sync with Str");

// ═══════════════════════════════════════════════════════════════
//  翻译函数
// ═══════════════════════════════════════════════════════════════
// 按当前系统语言三选一；systemLanguage 越界时回退到 English
inline const char* L3(const char* zh_cn, const char* zh_tw, const char* en) {
  switch (SETTINGS.systemLanguage) {
    case CrossPointSettings::LANG_ZH_CN: return zh_cn;
    case CrossPointSettings::LANG_ZH_TW: return zh_tw;
    default:                             return en;
  }
}

inline const char* L(Str key) {
  const uint16_t idx = static_cast<uint16_t>(key);
  if (idx >= static_cast<uint16_t>(Str::COUNT)) return "";
  return L3(STRINGS_ZH_CN[idx], STRINGS_ZH_TW[idx], STRINGS_EN[idx]);
}

// 清理 X-macro 污染
#undef STR
