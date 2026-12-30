# RecentTitleManager

A fast, lightweight Nintendo 3DS homebrew application built with `libctru` for browsing, sorting, searching, launching, and uninstalling installed SD card games.

一款基于 `libctru` 开发的轻量级任天堂 3DS 自制程序，用于快速浏览、排序、搜索、启动以及卸载 SD 卡上安装的游戏。

---

## Features / 功能特性

- **4 Sorting Modes / 4 种排序方式**:
  - **Recent (`[Recent]`)**: Default mode on startup; sorts games by last played time read from system activity log (`PTM` extdata). / 启动默认模式，读取系统游玩记录按最后游玩时间倒序排列。
  - **Name (`[Name]`)**: Sorts games alphabetically by title name (supports custom names in `sdmc:/3ds/titles.txt` and cached SMDH metadata). / 按游戏名称字母顺序排序（支持自定义名称与 SMDH 多语言标题）。
  - **Title ID (`[ID]`)**: Sorts games by 16-digit Title ID and displays Title IDs directly in the main list (with game names shown in the footer). / 按 16 位 Title ID 排序，并在主列表中直接显示 Title ID（底部信息栏同步显示游戏名称）。
  - **Install Time (`[Install]`)**: Sorts games by installation order with the most recently installed titles listed first. / 按游戏安装时间倒序排列（最新安装的游戏排在最前面）。
- **Instant Search & Filter / 搜索与结果过滤**:
  - Press `R` to open the 3DS system keyboard and filter the list by **Game Name** (case-insensitive) or **Title ID**. / 按 `R` 键调出系统软键盘，输入**游戏名称**（不区分大小写）或 **Title ID** 过滤并仅显示匹配的游戏列表。
  - Press `B` (or submit an empty search) to clear the filter and return to the full game list. / 按 `B` 键（或提交空搜索词）即可清空搜索过滤并恢复完整列表。
- **Fast Lazy-Loading & Local Name Cache / 懒加载与本地名称缓存**:
  - Renders 24x24 game icons and system fonts smoothly with on-demand SMDH loading, and automatically caches game titles to `sdmc:/3ds/name_cache.txt` for instant sorting and searching on subsequent launches. / 支持 24x24 游戏图标与系统字体渲染，采用按需懒加载机制，并自动将读取到的游戏名称缓存至 `sdmc:/3ds/name_cache.txt`，后续启动切换排序或搜索均可毫秒级响应。
- **Flexible Uninstallation / 三档灵活卸载清理**:
  - Choose between deleting everything (Game + Updates + DLC + Tickets + Luma files, keeping `locale.txt`), deleting the base game & ticket only (`[Y]`), or deleting only the base game title & folder while keeping the ticket and extras intact (`[A]`). / 支持全套彻底删除（游戏本体 + 补丁 + DLC + Ticket + Luma 文件夹，保留 `locale.txt`）、仅删除游戏本体与 Ticket（`[Y]`），以及仅删除游戏 Title 与主体文件夹并保留 Ticket 及补丁/DLC（`[A]`）。

---

## Controls / 按键说明

### Main List / 主列表界面

| Button / 按键 | Action / 功能 |
| :--- | :--- |
| **D-Pad Up / Down** (十字键 上/下) | Move cursor up / down (wraps around) / 上下移动光标（支持首尾循环） |
| **D-Pad Left / Right** (十字键 左/右) | Page up / down (6 titles per page) / 上下翻页（每次跳转 6 项） |
| **A** | Launch selected game / 直接启动选中的游戏 |
| **L** | Cycle sort mode (`Recent` → `Name` → `ID` → `Install`) and reset cursor to top / 循环切换排序方式并将光标重置到第一行 |
| **R** | Search and filter games by Name or Title ID / 输入游戏名称或 Title ID 进行搜索过滤 |
| **B** | Clear active search filter / 清空当前搜索过滤，恢复完整列表 |
| **X** | Enter delete confirmation for selected game / 进入选中游戏的删除确认界面 |
| **START** | Exit to Homebrew Launcher or HOME Menu / 退出程序 |

### Delete Confirmation / 删除确认界面

| Button / 按键 | Action / 功能 |
| :--- | :--- |
| **X** | Delete **Game + Updates + DLC + Tickets + Luma files** (keeps `locale.txt`) / 删除**游戏本体 + 更新补丁 + DLC + Ticket + Luma 文件夹**（保留 `locale.txt`） |
| **Y** | Delete **Base Game & Ticket only** (keeps Updates/DLC/Luma) / **仅删除游戏本体及 Ticket**（保留更新补丁、DLC 与 Luma 配置） |
| **A** | Delete **Base Game Title & Folder only** (keeps Ticket, Updates, DLC, and Luma files) / **仅删除游戏 Title 与主体文件夹**（保留 Ticket、更新补丁、DLC 与 Luma 配置） |
| **B** | Cancel deletion / 取消删除操作 |

---

## Custom Game Names & Cache / 自定义名称与缓存说明

- **Custom Names (`sdmc:/3ds/titles.txt`)**: You can override SMDH game names by creating `sdmc:/3ds/titles.txt` with `TitleID=CustomName` entries (one per line). / 如需自定义列表显示的游戏名称，可在 SD 卡创建 `sdmc:/3ds/titles.txt` 文件，按每行 `TitleID=自定义名称` 的格式填写：

```text
0004000000164800=Pokemon Sun
0004000000175E00=Pokemon Moon
```

- **Auto Name Cache (`sdmc:/3ds/name_cache.txt`)**: Automatically generated and updated by the app to speed up name sorting and keyword searches. Custom names in `titles.txt` always take priority. / 程序自动生成并维护的名称缓存文件，用于加速按名称排序与关键字搜索；`titles.txt` 中的自定义名称始终优先。

---

## Installation & Building / 安装与编译

### Installation / 安装方法
1. Download the latest `.3dsx` or `.cia` release from the [Releases](../../releases) page. / 从 [Releases](../../releases) 页面下载最新的 `.3dsx` 或 `.cia` 文件。
2. Place `RecentTitleManager.3dsx` into `sdmc:/3ds/` to launch via Homebrew Launcher, or install `RecentTitleManager.cia` using FBI. / 将 `.3dsx` 放入 `sdmc:/3ds/` 通过 Homebrew Launcher 启动，或使用 FBI 安装 `.cia` 到桌面。

### Building from Source / 从源码编译
Requires [devkitPro](https://devkitpro.org) with `devkitARM` and `libctru` installed:

需要安装配置好 `devkitARM` 与 `libctru` 的 [devkitPro](https://devkitpro.org) 环境：

```bash
make
```
