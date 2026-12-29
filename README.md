
RecentTitleManager

A lightweight Nintendo 3DS homebrew application that sorts installed SD card games by last played time, displays SMDH icons and multi-language titles, launches titles directly, and manages full or base-only Title/Ticket deletion.
一款轻量级的 Nintendo 3DS 自制软件，支持按最近游玩时间自动排序已安装的 SD 卡游戏，显示游戏图标与多语言名称，并提供一键快捷启动与双模式确认卸载功能。

English


Features

• Smart Activity Sorting: Reads the 3DS Activity Log shared extdata (0xF000000B) to sort installed SD card applications (00040000xxxxxxxx) by their most recent play timestamp (most recent first). Unplayed titles are appended in reverse installation order.
• SMDH Icon & Multi-Language Title Rendering: Lazily loads 24x24 game icons and localized titles directly from game SMDH metadata using the 3DS shared system font (with ASCII bitmap fallback).
• Direct Application Jump: Launches any selected title directly via the 3DS APT application jump service (APT_DoApplicationJump) without returning to the HOME Menu.
• Flexible Two-Step Removal (X / Y):
	• Full Removal (X -> X): Uninstalls the base game (0x00040000), its updates (0x0004000E), and DLC (0x0004008C) along with their tickets (AM_DeleteTitle & AM_DeleteTicket), and cleans up sdmc:/luma/titles/<TitleID>/ while preserving locale.txt.
	• Base Game Only (X -> Y): Uninstalls only the base game (0x00040000) and its ticket, leaving updates, DLC, and Luma3DS title patches untouched.
• Custom Title Names (titles.txt): Optionally overrides SMDH titles by mapping 16-character Title IDs to custom display names via sdmc:/3ds/titles.txt.
• Self-Exclusion: Automatically filters out RecentTitleManager itself from the game list.

Custom Game Names (Optional)

Game names are loaded automatically from SMDH metadata, but you can override any title by creating sdmc:/3ds/titles.txt with TITLEID=Name pairs (one per line):
text
0004000000030800=Mario Kart 7
0004000000055D00=Pokemon X
请谨慎使用此类代码。

Controls


Button	Action
D-Pad Up / Down	Move cursor up / down (wraps around)
L / R	Page up / page down (6 items per page)
A	Launch selected game
X	Enter delete confirmation mode:
• Press X again to delete game, updates, DLC, and Luma files (except locale.txt)
• Press Y to delete base game only
• Press B to cancel
START	Exit application


Installation & Permissions

1. Download RecentTitleManager.cia (recommended) or RecentTitleManager.3dsx from Releases.
2. Install .cia via FBI or place .3dsx in sdmc:/3ds/.
Note: Accessing Activity Log extdata (0xF000000B) and deleting titles/tickets requires appropriate am / fs service permissions (automatically granted when installed as a .cia on CFW).

Building from Source

1. Install devkitPro with devkitARM, libctru, makerom, and bannertool.
2. Clone the repository and run make:
bash
git clone https://github.com
cd RecentTitleManager
make
请谨慎使用此类代码。

中文说明


功能特性

• 按最近游玩时间智能排序：自动读取 3DS 官方“回忆记录册”共享存档（0xF000000B），解析各游戏的最后游玩时间戳，将 SD 卡上已安装的游戏（00040000xxxxxxxx）按“最近 -> 最久”排序；从未运行过的游戏则按安装顺序从新到旧排在列表后半部分。
• 游戏图标与多语言名称显示：懒加载读取游戏 SMDH 内的 24x24 小图标与多语言标题，并调用 3DS 系统字库渲染中/日/英等字符（若字库不可用则自动回退到内置点阵字体）。
• 一键快捷启动：通过 3DS 系统 APT 服务直接跳转运行选中的游戏，无需退回 HOME 菜单。
• 双模式安全卸载（X / Y 二次确认）：
	• 彻底清理（X -> X）：删除游戏本体（0x00040000）、更新补丁（0x0004000E）与 DLC（0x0004008C）及其对应的门票（Ticket），同时自动清理 sdmc:/luma/titles/<TitleID>/ 目录下除 locale.txt 之外的所有文件（若无 locale.txt 则连带删除空文件夹）。
	• 仅删本体（X -> Y）：仅删除游戏本体（0x00040000）与对应门票，保留该游戏的更新补丁、DLC 及 Luma3DS 补丁文件。
• 自定义游戏名称：支持读取 sdmc:/3ds/titles.txt 配置文件，将 16 位 Title ID 映射为自定义显示名称（优先级高于 SMDH 名称）。
• 自动排除自身：列表会自动过滤掉 RecentTitleManager 自身，避免误操作或占据首行位置。

自定义名称配置（可选）

程序默认自动读取游戏的 SMDH 名称。如需为特定游戏指定自定义别名，可在 SD 卡创建 sdmc:/3ds/titles.txt，按 16位TitleID=显示名称 的格式逐行添加：
text
0004000000030800=Mario Kart 7
0004000000055D00=Pokemon X
请谨慎使用此类代码。

按键说明


按键	功能
十字键 上 / 下	上下移动光标（支持首尾循环）
L / R 键	向上 / 向下翻页（每页 6 项）
A 键	启动当前选中的游戏
X 键	进入删除确认状态：
• 再次按 X 键：删除游戏本体、Updates、DLC 及 Luma 目录中除 locale.txt 外的内容
• 按 Y 键：仅删除游戏本体（保留 Updates、DLC 和 Luma 文件）
• 按 B 键：取消删除
START 键	退出程序


安装与权限说明

1. 前往 Releases 页面下载最新的 RecentTitleManager.cia（推荐）或 RecentTitleManager.3dsx。
2. 使用 FBI 安装 .cia 文件，或将 .3dsx 放入 sdmc:/3ds/ 目录。
注意：读取“回忆记录册”共享存档及执行卸载操作需要 am 与 fs 系统服务权限（在自制系统下安装 .cia 版本即可正常获取全部权限）。

本地编译

1. 安装 devkitPro 并配置 devkitARM、libctru、makerom 与 bannertool。
2. 克隆仓库并执行编译：
bash
git clone https://github.com
cd RecentTitleManager
make

