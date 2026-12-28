RecentTitleManager

A lightweight Nintendo 3DS homebrew application for viewing, launching, and managing recently played titles.
一款轻量级的 Nintendo 3DS 自制软件，用于查看、快速启动及管理最近游玩的软件/游戏记录。

English


Features

• Recent Titles List: Automatically reads system play history / title records and displays recently launched apps and games with their SMDH icons and names.
• Quick Launch: Boot directly into any selected title from the list without returning to the HOME Menu.
• Record Management: View Title IDs, media types (SD / Game Card / NAND), and manage or clean up recent title entries.
• Native CIA & 3DSX Support: Built with devkitARM and libctru, available as both .cia (installable to HOME Menu) and .3dsx (for Homebrew Launcher).

Installation

1. Download the latest RecentTitleManager.cia or RecentTitleManager.3dsx from the Releases page.
2. CIA Version: Copy RecentTitleManager.cia to your SD card and install it using FBI.
3. 3DSX Version: Copy RecentTitleManager.3dsx to /3ds/ on your SD card and launch it via the Homebrew Launcher.

Controls


Button	Action
D-Pad Up / Down
	Navigate through the title list
A
	Launch selected title
X / Y
	Manage / delete selected record (customize based on your actual keybindings)
START
	Exit to HOME Menu / Homebrew Launcher


Building from Source

This project is configured with GitHub Actions for automated builds. To compile locally:
1. Install devkitPro along with devkitARM, libctru, citro2d / citro3d, makerom, and bannertool.
2. Clone the repository and run make:bash
git clone https://github.com/lookjoil/RecentTitleManager.git
cd RecentTitleManager
make
请谨慎使用此类代码。
3. The compiled .cia and .3dsx files will be generated in the project root directory.

中文说明


功能特性

• 最近游玩列表：自动读取系统应用记录，直观展示最近启动过的游戏与自制软件的 SMDH 图标及名称。
• 快捷启动：无需返回主菜单（HOME 菜单），可直接在列表内一键启动选中的软件。
• 记录与信息管理：查看软件的 Title ID、存储介质类型（SD 卡 / 卡带 / NAND），并对最近记录进行清理或管理。
• 双格式支持：基于 devkitARM 与 libctru 开发，同时提供可安装至主界面的 .cia 格式与适用于 Homebrew Launcher 的 .3dsx 格式。

安装方法

1. 前往仓库的 Releases 页面下载最新的 RecentTitleManager.cia 或 RecentTitleManager.3dsx。
2. CIA 版本：将 RecentTitleManager.cia 复制到 SD 卡中，使用 FBI 进行安装。
3. 3DSX 版本：将 RecentTitleManager.3dsx 放入 SD 卡的 /3ds/ 目录下，通过 Homebrew Launcher 启动。

按键说明


按键	功能
十字键 上 / 下
	上下切换选择列表中的软件
A 键
	启动当前选中的软件
X / Y 键
	管理 / 删除当前记录 （请根据你代码中的实际按键映射修改）
START 键
	退出并返回 HOME 菜单 / Homebrew Launcher


本地编译

本仓库已配置 GitHub Actions 自动构建工作流。如需在本地手动编译：
1. 安装 devkitPro 开发环境，并确保已配置 devkitARM、libctru、citro2d / citro3d、makerom 与 bannertool。
2. 克隆本仓库并执行 make：bash
git clone https://github.com/lookjoil/RecentTitleManager.git
cd RecentTitleManager
make
请谨慎使用此类代码。
3. 编译完成后，根目录将生成对应的 .cia 与 .3dsx 文件。

Credits & Acknowledgments / 致谢

• devkitPro / libctru for the Nintendo 3DS homebrew toolchain.
