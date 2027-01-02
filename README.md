# RecentTitleManager

A fast, lightweight Nintendo 3DS homebrew application built with `libctru` for browsing, sorting, searching, launching, and uninstalling installed SD card games.  
一款基于 `libctru` 开发的轻量级任天堂 3DS 自制程序，用于快速浏览、排序、搜索、启动以及卸载 SD 卡上安装的游戏。

---

## English

### ✨ Features

- **Bilingual UI (`[SELECT]` Switch & Persistent Config)**:
  - Supports both **Simplified Chinese** (default) and **English** interfaces rendered via the 3DS shared system font.
  - Press **`SELECT`** on the main list screen to toggle between Chinese and English on the fly—your preference is automatically saved to `sdmc:/3ds/rtm_lang.ini` (`LANG=ZH` / `LANG=EN`).
- **4 Sorting Modes (`[L]`)**:
  - **Recent (`[Recent]`)**: Default mode on startup; sorts games by last played time read from the system activity log (`PTM` extdata).
  - **Name (`[Name]`)**: Sorts games alphabetically by title name (supports custom names in `sdmc:/3ds/titles.txt` and cached SMDH metadata).
  - **Title ID (`[ID]`)**: Sorts games by 16-digit Title ID and displays Title IDs directly in the main list (with game names shown in the footer).
  - **Install Time (`[Install]`)**: Sorts games by installation order with the most recently installed titles listed first.
- **Instant Search & Filter (`[R]`)**:
  - Press `R` to open the 3DS software keyboard (`swkbd`, automatically switches to standard IME with predictive input in Chinese mode, or QWERTY layout in English mode) and filter the list by **Game Name** (case-insensitive) or **Title ID**.
  - Press `B` (or submit an empty search) to clear the filter and return to the full game list.
- **Fast Lazy-Loading & Local Name Cache**:
  - Renders 24x24 game icons and native system shared fonts smoothly with on-demand SMDH loading, displays `+U` (Update) / `+D` (DLC) / `+Luma` (Luma mods/patches) badges in the footer, and automatically caches game titles to `sdmc:/3ds/name_cache.txt`.
- **Granular 6-Mode Uninstallation & Fast Luma Cleanup (`[X]`)**:
  - Delete everything at once (`[X]`), delete base game & ticket only (`[Y]`), delete base game title only while keeping the ticket (`[A]`), or individually remove Updates (`[L]`), DLC (`[R]`), or Luma title files (`[SELECT]`, using native `FSUSER` recursive deletion while preserving `locale.txt` in uppercase Title ID folders).

### 📦 Installation

1. Download the latest `RecentTitleManager.3dsx` or `RecentTitleManager.cia` from the [Releases](../../releases) page.
2. Place `RecentTitleManager.3dsx` into `sdmc:/3ds/` to launch via the Homebrew Launcher, or install `RecentTitleManager.cia` onto your HOME Menu using FBI.

### 🎮 Controls & Usage

#### Main List Screen
- **D-Pad (Up / Down)**: Move cursor up / down (wraps around).
- **D-Pad (Left / Right)**: Page up / down (6 titles per page).
- **A**: Launch the selected game directly.
- **L**: Cycle sort mode (`Recent` → `Name` → `ID` → `Install`) and reset the cursor to the top.
- **R**: Search and filter games by Name or Title ID.
- **SELECT**: Toggle UI language between **Simplified Chinese** and **English** (saved automatically to `sdmc:/3ds/rtm_lang.ini`).
- **B**: Clear the active search filter and restore the full list.
- **X**: Enter delete confirmation for the selected game.
- **START**: Exit back to the Homebrew Launcher or HOME Menu.

#### Delete Confirmation
- **X**: Delete **Game + Updates + DLC + Tickets + Luma files** (preserves `locale.txt`).
- **Y**: Delete **Base Game & Ticket only** (keeps Updates/DLC/Luma).
- **A**: Delete **Base Game Title & Folder only** (keeps Ticket, Updates, DLC, and Luma files).
- **L** *(shown when `+U` exists)*: Delete **Updates & Update Ticket only**.
- **R** *(shown when `+D` exists)*: Delete **DLC & DLC Ticket only**.
- **SELECT** (`[S]Luma`, *shown when `+Luma` files exist*): Clean **`sdmc:/luma/titles/<TitleID>/` files only** (preserves `locale.txt`).
- **B**: Cancel deletion.

### 📝 Custom Game Names & Cache

- **Custom Names (`sdmc:/3ds/titles.txt`)**: Override SMDH game names by creating `sdmc:/3ds/titles.txt` with `TitleID=CustomName` entries (one per line):

```text
0004000000164800=Pokemon Sun
0004000000175E00=Pokemon Moon
```

- **Auto Name Cache (`sdmc:/3ds/name_cache.txt`)**: Automatically generated and updated by the app to speed up name sorting and keyword searches. Custom names in `titles.txt` always take priority.

### 🛠️ Building from Source

Requires [devkitPro](https://devkitpro.org) with `devkitARM` and `libctru` installed:

```bash
make
```

---

## 简体中文

### ✨ 项目特点

- **中英双语界面与配置记忆（`[SELECT]` 键实时切换）**:
  - 接入 3DS 原生系统共享字库渲染高清中文界面，默认启动为**简体中文**。
  - 在主列表界面按 **`SELECT`** 键可随时在**简体中文**与**英文**之间无缝切换，语言偏好会自动写入 `sdmc:/3ds/rtm_lang.ini`（`LANG=ZH` / `LANG=EN`）持久保存。
- **4 种排序方式（`[L]` 键）**:
  - **最近 / Recent（`[最近]` / `[Recent]`）**: 启动默认模式，读取系统游玩记录（`PTM` extdata）按最后游玩时间倒序排列。
  - **名称 / Name（`[名称]` / `[Name]`）**: 按游戏名称字母顺序排序（支持 `sdmc:/3ds/titles.txt` 自定义别名与 SMDH 多语言标题）。
  - **编号 / Title ID（`[编号]` / `[ID]`）**: 按 16 位 Title ID 排序，并在主列表中直接显示 Title ID（底部信息栏同步显示游戏名称）。
  - **安装 / Install Time（`[安装]` / `[Install]`）**: 按游戏安装时间倒序排列（最新安装的游戏排在最前面）。
- **关键词搜索与结果过滤（`[R]` 键）**:
  - 按 `R` 键调出 3DS 系统原生软键盘（中文模式下自动启用标准系统输入法与联想输入，支持直接输入中文搜索；英文模式下使用 QWERTY 英文键盘），输入**游戏名称**（不区分大小写）或 **Title ID** 过滤并仅显示匹配的游戏列表。
  - 按 `B` 键（或提交空搜索词）即可清空搜索过滤并恢复完整列表。
- **懒加载高速界面与本地名称缓存**:
  - 支持 24×24 游戏图标与 3DS 系统共享字库渲染，采用按需懒加载机制，底部状态栏醒目展示 `+U`（更新补丁）/ `+D`（DLC）/ `+Luma`（Luma 汉化补丁/金手指等文件）标识，并自动将游戏名称缓存至 `sdmc:/3ds/name_cache.txt`。
- **六档精细化卸载与高速 Luma 清理（`[X]` 键）**:
  - 支持全套彻底删除（`[X]`）、仅删除游戏本体与 Ticket（`[Y]`）、仅删除游戏 Title 保留 Ticket（`[A]`），以及单独删除更新补丁（`[L]`）、单独删除 DLC（`[R]`）或单独清理 Luma 补丁目录（`[SELECT]`，采用内核级秒删并自动在纯大写 Title ID 目录下保留 `locale.txt`）。

### 📦 安装方法

1. 从本项目的 [Releases](../../releases) 页面下载最新的 `RecentTitleManager.3dsx` 或 `RecentTitleManager.cia`。
2. 将 `RecentTitleManager.3dsx` 放入 `sdmc:/3ds/` 目录通过 Homebrew Launcher 启动，或使用 FBI 安装 `RecentTitleManager.cia` 到桌面。

### 🎮 按键说明与使用教程

#### 主列表界面
- **十字键 上 / 下**: 上下移动光标（支持首尾循环）。
- **十字键 左 / 右**: 上下翻页（每次跳转 6 项）。
- **A 键**: 直接启动选中的游戏。
- **L 键**: 循环切换排序方式（`最近` → `名称` → `编号` → `安装`），并将光标重置到第一行。
- **R 键**: 调出系统软键盘，输入游戏名称或 Title ID 进行搜索过滤。
- **SELECT 键**: 在**简体中文**与**英文**界面之间实时切换，并将设置保存至 `sdmc:/3ds/rtm_lang.ini`。
- **B 键**: 清空当前搜索过滤，恢复完整游戏列表。
- **X 键**: 进入选中游戏的删除确认状态。
- **START 键**: 退出程序返回 Homebrew Launcher 或桌面。

#### 删除确认状态
- **X 键**: 删除 **游戏本体 + 更新补丁 + DLC + Ticket + Luma 文件夹**（自动保留 `locale.txt`）。
- **Y 键**: **仅删除游戏本体及 Ticket**（保留更新补丁、DLC 与 Luma 配置）。
- **A 键**: **仅删除游戏 Title 与主体文件夹**（保留 Ticket、更新补丁、DLC 与 Luma 配置）。
- **L 键** *（仅存在 `+U` 更新补丁时显示）*: **仅删除更新补丁及更新 Ticket**。
- **R 键** *（仅存在 `+D` DLC 时显示）*: **仅删除 DLC 及 DLC Ticket**。
- **SELECT 键**（底部提示 `[S]Luma`，*仅 `sdmc:/luma/titles/<TitleID>/` 下存在除 `locale.txt` 外的补丁/金手指文件时显示*）: **仅高速清理该游戏的 Luma 文件夹内容**（自动保留原 `locale.txt` 跨区设置）。
- **B 键**: 取消删除操作。

### 📝 自定义名称与缓存说明

- **自定义名称（`sdmc:/3ds/titles.txt`）**: 如需自定义列表显示的游戏名称，可在 SD 卡创建 `sdmc:/3ds/titles.txt` 文件，按每行 `TitleID=自定义名称` 的格式填写：

```text
0004000000164800=Pokemon Sun
0004000000175E00=Pokemon Moon
```

- **自动名称缓存（`sdmc:/3ds/name_cache.txt`）**: 程序自动生成并维护的名称缓存文件，用于加速按名称排序与关键字搜索；`titles.txt` 中的自定义名称始终优先。

### 🛠️ 源码编译

需要安装配置好 `devkitARM` 与 `libctru` 的 [devkitPro](https://devkitpro.org) 环境：

```bash
make
```

