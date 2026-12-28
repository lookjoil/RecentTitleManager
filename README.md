RecentTitleManager

A lightweight Nintendo 3DS homebrew application that sorts installed SD card games by last played time, launches titles directly, and manages Title/Ticket deletion.
一款轻量级的 Nintendo 3DS 自制软件，支持按最近游玩时间自动排序已安装的 SD 卡游戏，并提供一键快捷启动与双键确认卸载（同时清理 Title 与 Ticket）功能。

English


Features

• Smart Activity Sorting: Reads the 3DS Activity Log shared extdata (0xF000000B) to sort installed SD card applications (00040000xxxxxxxx) by their most recent play timestamp (most recent first). Unplayed titles are appended in reverse installation order.
• Direct Application Jump: Launches any selected title directly via the 3DS APT application jump service (APT_DoApplicationJump) without returning to the HOME Menu.
• Safe Title & Ticket Removal: Uninstalls both the game title and its ticket from the SD card (AM_DeleteTitle & AM_DeleteTicket) with a two-step confirmation prompt to prevent accidental deletion.
• Custom Title Names (titles.txt): Supports mapping 16-character Title IDs to custom display names via sdmc:/3ds/titles.txt.
• Self-Exclusion: Automatically filters out RecentTitleManager itself from the game list.

Custom Game Names (Optional)

Because the built-in framebuffer renderer uses an ASCII bitmap font, titles default to displaying their 16-digit Title ID. You can assign custom English/ASCII names by creating sdmc:/3ds/titles.txt with TITLEID=Name pairs (one per line):
text
0004000000030800=Mario Kart 7
0004000000055D00=Pokemon X
请谨慎使用此类代码。

Controls


Button	Action
D-Pad Up / Down
	Move cursor up / down (wraps around)
L / R
	Page up / page down (11 items per page)
A
	Launch selected game
X
	Enter delete confirmation mode (press X again to confirm deletion, or B to cancel)
START
	Exit application


Installation & Permissions

1. Download RecentTitleManager.cia (recommended) or RecentTitleManager.3dsx from Releases.
2. Install .cia via FBI or place .3dsx in sdmc:/3ds/.
Note: Accessing Activity Log extdata (0xF000000B) and deleting titles/tickets requires appropriate am / fs service permissions (automatically granted when installed as a .cia on CFW).

Building from Source

1. Install devkitPro with devkitARM, libctru, makerom, and bannertool.
2. Clone the repository and run make:bash
git clone https://github.com/lookjoil/RecentTitleManager.git
cd RecentTitleManager
make
请谨慎使用此类代码。

中文说明


功能特性

• 按最近游玩时间智能排序：自动读取 3DS 官方“回忆记录册”共享存档（0xF000000B），解析各游戏的最后游玩时间戳，将 SD 卡上已安装的游戏（00040000xxxxxxxx）按“最近 -> 最久”排序；从未运行过的游戏则按安装顺序从新到旧排在列表后半部分。
• 一键快捷启动：通过 3DS 系统 APT 服务直接跳转运行选中的游戏，无需退回 HOME 菜单。
• 安全卸载（双键确认）：支持一键彻底删除 SD 卡上的游戏本体及对应门票（AM_DeleteTitle & AM_DeleteTicket），并提供二次确认界面防止误删。
• 自定义游戏名称：支持读取 sdmc:/3ds/titles.txt 配置文件，将 16 位 Title ID 映射为自定义显示名称。
• 自动排除自身：列表会自动过滤掉 RecentTitleManager 自身，避免误操作或占占首行位置。

自定义名称配置（可选）

由于程序采用轻量级内置点阵字库渲染界面，默认以 16 位 Title ID 显示游戏。你可以在 SD 卡创建 sdmc:/3ds/titles.txt，按 16位TitleID=显示名称 的格式逐行添加英文/ASCII 别名：
text
0004000000030800=Mario Kart 7
0004000000055D00=Pokemon X
请谨慎使用此类代码。

按键说明


按键	功能
十字键 上 / 下
	上下移动光标（支持首尾循环）
L / R 键
	向上 / 向下翻页（每页 11 项）
A 键
	启动当前选中的游戏
X 键
	进入删除确认状态（再次按 X 确认删除 Title 与 Ticket，按 B 取消）
START 键
	退出程序


安装与权限说明

1. 前往 Releases 页面下载最新的 RecentTitleManager.cia（推荐）或 RecentTitleManager.3dsx。
2. 使用 FBI 安装 .cia 文件，或将 .3dsx 放入 sdmc:/3ds/ 目录。
注意：读取“回忆记录册”共享存档及执行卸载操作需要 am 与 fs 系统服务权限（在自制系统下安装 .cia 版本即可正常获取全部权限）。

本地编译

1. 安装 devkitPro 并配置 devkitARM、libctru、makerom 与 bannertool。
2. 克隆仓库并执行编译：bash
git clone https://github.com/lookjoil/RecentTitleManager.git
cd RecentTitleManager
make
请谨慎使用此类代码。
