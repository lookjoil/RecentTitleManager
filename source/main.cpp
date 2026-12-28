#include <3ds.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <algorithm>
#include <unordered_map>
#include <unordered_set>

extern const u8 default_font_bin[];

static const int SCREEN_W = 400;
static const int SCREEN_H = 240;

struct Color { u8 r, g, b; };

static const Color COL_BG      = { 18,  22,  30};
static const Color COL_WHITE   = {240, 240, 240};
static const Color COL_CYAN    = { 80, 220, 255};
static const Color COL_GREEN   = { 80, 240, 120};
static const Color COL_YELLOW  = {255, 220,  60};
static const Color COL_GRAY    = {140, 150, 165};
static const Color COL_RED     = {255,  90,  90};
static const Color COL_SEL_BG  = { 40,  55,  80};
static const Color COL_WARN_BG = { 90,  25,  25};

void clearScreen(u8* fb, Color c) {
    if (!fb) return;
    for (int i = 0; i < SCREEN_W * SCREEN_H; ++i) {
        fb[i * 3 + 0] = c.b;
        fb[i * 3 + 1] = c.g;
        fb[i * 3 + 2] = c.r;
    }
}

void drawRect(u8* fb, int x, int y, int w, int h, Color c) {
    if (!fb) return;
    for (int dy = 0; dy < h; ++dy) {
        int py = y + dy;
        if (py < 0 || py >= SCREEN_H) continue;
        for (int dx = 0; dx < w; ++dx) {
            int px = x + dx;
            if (px < 0 || px >= SCREEN_W) continue;
            int idx = (px * SCREEN_H + (SCREEN_H - 1 - py)) * 3;
            fb[idx + 0] = c.b;
            fb[idx + 1] = c.g;
            fb[idx + 2] = c.r;
        }
    }
}

void drawMedChar(u8* fb, int x, int y, char ch, Color c) {
    const u8* glyph = default_font_bin + ((unsigned char)ch) * 8;
    for (int row = 0; row < 8; ++row) {
        u8 bits = glyph[row];
        int dy0 = (row * 3) / 2;
        int dy1 = ((row + 1) * 3) / 2;
        int h = dy1 - dy0;
        for (int col = 0; col < 8; ++col) {
            if (bits & (1 << (7 - col))) {
                int dx0 = (col * 3) / 2;
                int dx1 = ((col + 1) * 3) / 2;
                drawRect(fb, x + dx0, y + dy0, dx1 - dx0, h, c);
            }
        }
    }
}

void drawMedText(u8* fb, int x, int y, const std::string& text, Color c) {
    int curX = x;
    for (char ch : text) {
        if (curX + 12 > SCREEN_W) break;
        drawMedChar(fb, curX, y, ch, c);
        curX += 12;
    }
}

struct GameEntry {
    u64 titleId;
    std::string titleIdStr;
    std::string name;
};

std::unordered_map<std::string, std::string> loadCustomNames() {
    std::unordered_map<std::string, std::string> map;
    FILE* f = fopen("sdmc:/3ds/titles.txt", "r");
    if (!f) return map;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        std::string s(line);
        size_t eq = s.find('=');
        if (eq == std::string::npos) continue;
        std::string k = s.substr(0, eq);
        std::string v = s.substr(eq + 1);
        while (!v.empty() && (v.back() == '\r' || v.back() == '\n' || v.back() == ' ')) v.pop_back();
        if (k.size() == 16 && !v.empty()) {
            std::transform(k.begin(), k.end(), k.begin(), ::toupper);
            map[k] = v;
        }
    }
    fclose(f);
    return map;
}

std::string formatTitleId(u64 tid) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%016llX", (unsigned long long)tid);
    return std::string(buf);
}

// 全局状态提示，方便确认 ptm:play 是否成功读取到游玩记录
// 全局状态提示，方便确认 ptm:play 是否成功读取到游玩记录
static std::string g_ptmStatus = "";

std::vector<GameEntry> loadRecentGames() {
    std::vector<GameEntry> result;
    auto customNames = loadCustomNames();
    std::unordered_map<u64, GameEntry> installedMap;
    std::vector<u64> installedOrder;

    // 获取当前正在运行的程序自身的 Title ID，自动将其从列表中排除（避免排在第一位或误删自身）
    u64 selfTid = 0;
    APT_GetProgramID(&selfTid);

    // 1. 获取当前 SD 卡上所有已安装的普通游戏 (00040000xxxxxxxx)
    u32 count = 0;
    if (R_SUCCEEDED(AM_GetTitleCount(MEDIATYPE_SD, &count)) && count > 0) {
        std::vector<u64> tids(count);
        u32 readCount = 0;
        if (R_SUCCEEDED(AM_GetTitleList(&readCount, MEDIATYPE_SD, count, tids.data()))) {
            for (u32 i = 0; i < readCount; ++i) {
                u64 tid = tids[i];
                // 跳过 RecentTitleManager 自身
                if (tid == selfTid || tid == 0x0004000000F3DB50ULL) {
                    continue;
                }
                if ((tid >> 32) == 0x00040000ULL) {
                    std::string tidStr = formatTitleId(tid);
                    std::string dispName = customNames.count(tidStr) ? customNames[tidStr] : tidStr;
                    installedMap[tid] = { tid, tidStr, dispName };
                    installedOrder.push_back(tid);
                }
            }
        }
    }


    // 记录每款游戏“最后一次游玩的时间戳” (titleId -> 最大 timestamp)
    std::unordered_map<u64, u32> lastPlayedTime;
    size_t totalScanned = 0;

    // 2. 挂载官方“回忆记录册”的共享存档 (ARCHIVE_SHARED_EXTDATA = 0xF000000B)
    u32 extDataPath[3] = { MEDIATYPE_NAND, 0xF000000B, 0 };
    FS_Path archPath = { PATH_BINARY, sizeof(extDataPath), extDataPath };

    FS_Archive extArchive = 0;
    Result archRes = FSUSER_OpenArchive(&extArchive, ARCHIVE_SHARED_EXTDATA, archPath);
    if (R_SUCCEEDED(archRes)) {
        Handle dirHandle = 0;
        if (R_SUCCEEDED(FSUSER_OpenDirectory(&dirHandle, extArchive, fsMakePath(PATH_ASCII, "/")))) {
            FS_DirectoryEntry entries[16];
            u32 entriesRead = 0;
            while (R_SUCCEEDED(FSDIR_Read(dirHandle, &entriesRead, 16, entries)) && entriesRead > 0) {
                for (u32 d = 0; d < entriesRead; ++d) {
                    char fname[64] = "/";
                    int pos = 1;
                    for (int k = 0; k < 60 && entries[d].name[k] != 0; ++k) {
                        fname[pos++] = (char)(entries[d].name[k] & 0x7F);
                    }
                    fname[pos] = '\0';

                    Handle fileHandle = 0;
                    if (R_SUCCEEDED(FSUSER_OpenFile(&fileHandle, extArchive, fsMakePath(PATH_ASCII, fname), FS_OPEN_READ, 0))) {
                        u64 fileSize = 0;
                        FSFILE_GetSize(fileHandle, &fileSize);

                        if (fileSize >= 24 && fileSize <= 2 * 1024 * 1024) {
                            std::vector<u8> buf((size_t)fileSize);
                            u32 bytesRead = 0;
                            if (R_SUCCEEDED(FSFILE_Read(fileHandle, &bytesRead, 0, buf.data(), (u32)fileSize))) {
                                totalScanned += bytesRead / 24;

                                // 关键修复：以 4 字节步长免对齐扫描，彻底杜绝文件头长度差异导致的偏移错位！
                                // 当扫到 00040000xxxxxxxx 时，向后读取关联的 32 位时间戳（取最大值作为最后游玩时间）
                                for (size_t offset = 0; offset + 24 <= bytesRead; offset += 4) {
                                    u64 tid = 0;
                                    memcpy(&tid, buf.data() + offset, sizeof(u64));

                                    if ((tid >> 32) == 0x00040000ULL && installedMap.count(tid)) {
                                        // 3DS 游玩记录中，TitleID 后的第 +8/+12/+16 字节存放游玩时长、次数和最后游玩时间戳
                                        // 2000年后的3DS时间戳（以2000-01-01为起点的秒数）均大于 300,000,000 (约2009年之后)
                                        u32 w1 = 0, w2 = 0, w3 = 0, w4 = 0;
                                        memcpy(&w1, buf.data() + offset + 8,  sizeof(u32));
                                        memcpy(&w2, buf.data() + offset + 12, sizeof(u32));
                                        memcpy(&w3, buf.data() + offset + 16, sizeof(u32));
                                        memcpy(&w4, buf.data() + offset + 20, sizeof(u32));

                                        // 获取当前 3DS 系统时钟（osGetTime 返回自 1900-01-01 起的毫秒数，减去 100年 转为 2000-01-01 起的秒数）
                                        u64 nowMs = osGetTime();
                                        u32 now3dsSec = (nowMs > 3155673600000ULL)
                                            ? (u32)((nowMs - 3155673600000ULL) / 1000ULL)
                                            : 1600000000U;
                                        u32 maxValidTs = now3dsSec + 86400U; // 允许最多 1 天时差，过滤掉历史误调未来年份产生的异常记录

                                        u32 bestTs = 0;
                                        u32 candidates[4] = { w1, w2, w3, w4 };
                                        for (u32 c : candidates) {
                                            if (c > 315000000U && c <= maxValidTs && c > bestTs) {
                                                bestTs = c;
                                            }
                                        }


                                        // 如果未匹配到大于 315000000 的时间戳，则用文件位置序号作为保底顺序
                                        if (bestTs == 0) {
                                            bestTs = (u32)(offset / 4);
                                        }

                                        if (!lastPlayedTime.count(tid) || bestTs > lastPlayedTime[tid]) {
                                            lastPlayedTime[tid] = bestTs;
                                        }
                                    }
                                }
                            }
                        }
                        FSFILE_Close(fileHandle);
                    }
                }
            }
            FSDIR_Close(dirHandle);
        }
        FSUSER_CloseArchive(extArchive);

        // 将所有游玩过的已安装游戏按“最后一次游玩时间戳”从大到小（最近 -> 最久）精确排序
        std::vector<std::pair<u32, u64>> sortedPlayed;
        for (const auto& kv : lastPlayedTime) {
            sortedPlayed.push_back({ kv.second, kv.first });
        }
        std::sort(sortedPlayed.begin(), sortedPlayed.end(),
            [](const std::pair<u32, u64>& a, const std::pair<u32, u64>& b) {
                return a.first > b.first;
            });

        std::unordered_set<u64> addedSet;
        for (const auto& item : sortedPlayed) {
            result.push_back(installedMap[item.second]);
            addedSet.insert(item.second);
        }

        g_ptmStatus = "Log:" + std::to_string(sortedPlayed.size()) + "/" + std::to_string(totalScanned);

        // 3. 从未在“回忆记录册”中启动过的游戏，按安装顺序从新到旧补充在列表后半部分
        for (int i = (int)installedOrder.size() - 1; i >= 0; --i) {
            u64 tid = installedOrder[i];
            if (!addedSet.count(tid)) {
                result.push_back(installedMap[tid]);
                addedSet.insert(tid);
            }
        }
    } else {
        char buf[32];
        snprintf(buf, sizeof(buf), "NoExt:%08lX", archRes);
        g_ptmStatus = std::string(buf);
        for (int i = (int)installedOrder.size() - 1; i >= 0; --i) {
            result.push_back(installedMap[installedOrder[i]]);
        }
    }

    return result;
}


// 直接运行选中的游戏 (通过 3DS APT 应用跳转服务)
bool launchTitle(u64 titleId, std::string& msg) {
    u8 param[0x300];
    u8 hmac[0x20];
    memset(param, 0, sizeof(param));
    memset(hmac, 0, sizeof(hmac));

    Result res = APT_PrepareToDoApplicationJump(0, titleId, MEDIATYPE_SD);
    if (R_FAILED(res)) {
        char buf[64];
        snprintf(buf, sizeof(buf), "Prep Err: %08lX", res);
        msg = std::string(buf);
        return false;
    }

    res = APT_DoApplicationJump(param, sizeof(param), hmac);
    if (R_FAILED(res)) {
        char buf[64];
        snprintf(buf, sizeof(buf), "Jump Err: %08lX", res);
        msg = std::string(buf);
        return false;
    }
    return true;
}

bool deleteTitleAndTicket(u64 titleId, std::string& msg) {
    Result resTitle = AM_DeleteTitle(MEDIATYPE_SD, titleId);
    Result resTicket = AM_DeleteTicket(titleId);
    if (R_FAILED(resTitle) && R_FAILED(resTicket)) {
        char buf[64];
        snprintf(buf, sizeof(buf), "Err: %08lX", resTitle);
        msg = std::string(buf);
        return false;
    }
    msg = "Deleted Title & Ticket!";
    return true;
}

void renderUI(const std::vector<GameEntry>& games, int cursor, bool confirmDelete, const std::string& statusMsg) {
    u16 fbW = 0, fbH = 0;
    u8* fb = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, &fbW, &fbH);
    clearScreen(fb, COL_BG);

    char headerBuf[48];
    snprintf(headerBuf, sizeof(headerBuf), "Games (%d/%d) %s", games.empty() ? 0 : cursor + 1, (int)games.size(), g_ptmStatus.c_str());
 

    drawMedText(fb, 10, 4, headerBuf, COL_CYAN);
    drawRect(fb, 8, 19, 384, 1, COL_GRAY);

    if (games.empty()) {
        drawMedText(fb, 20, 95, "No SD Games Found.", COL_GRAY);
    } else {
        int maxVisible = 11;
        int startIdx = 0;
        if (cursor >= maxVisible) startIdx = cursor - maxVisible + 1;
        int endIdx = std::min((int)games.size(), startIdx + maxVisible);

        int rowY = 23;
        for (int i = startIdx; i < endIdx; ++i) {
            bool isSelected = (i == cursor);
            if (isSelected) {
                drawRect(fb, 8, rowY - 1, 384, 14, confirmDelete ? COL_WARN_BG : COL_SEL_BG);
                drawMedText(fb, 10, rowY, ">", COL_YELLOW);
            }

            std::string dispName = games[i].name;
            if (dispName.size() > 30) dispName = dispName.substr(0, 30);
            drawMedText(fb, 26, rowY, dispName, isSelected ? COL_YELLOW : COL_WHITE);

            rowY += 15;
        }
    }

    drawRect(fb, 8, 191, 384, 1, COL_GRAY);

    if (confirmDelete && !games.empty()) {
        drawMedText(fb, 10, 196, "ID:" + games[cursor].titleIdStr, COL_YELLOW);
        drawMedText(fb, 10, 214, "[X]CONFIRM DELETE   [B]Cancel", COL_RED);
    } else {
        if (!games.empty()) {
            drawMedText(fb, 10, 196, "ID:" + games[cursor].titleIdStr, COL_GRAY);
        }
        if (!statusMsg.empty()) {
            drawMedText(fb, 10, 214, statusMsg, COL_GREEN);
        } else {
            drawMedText(fb, 10, 214, "[A]Run [X]Del [L/R]Pg [START]Exit", COL_WHITE);
        }
    }

    gfxFlushBuffers();
    gfxSwapBuffers();
}

int main(int argc, char** argv) {
    gfxInitDefault();
    gfxSetDoubleBuffering(GFX_TOP, true);

    Result amRes = amInit();
    auto games = R_SUCCEEDED(amRes) ? loadRecentGames() : decltype(loadRecentGames())();
    std::string statusMsg = R_SUCCEEDED(amRes) ? "" : "amInit failed!";

    int cursor = 0;
    bool confirmDelete = false;
    renderUI(games, cursor, confirmDelete, statusMsg);

    while (aptMainLoop()) {
        hidScanInput();
        u32 kDown = hidKeysDown();
        if (kDown & KEY_START) break;

        if (confirmDelete) {
            if (kDown & KEY_X) {
                if (!games.empty() && deleteTitleAndTicket(games[cursor].titleId, statusMsg)) {
                    games.erase(games.begin() + cursor);
                    if (cursor >= (int)games.size() && cursor > 0) cursor--;
                }
                confirmDelete = false;
                renderUI(games, cursor, confirmDelete, statusMsg);
            } else if (kDown & KEY_B) {
                confirmDelete = false;
                statusMsg = "Canceled.";
                renderUI(games, cursor, confirmDelete, statusMsg);
            }
        } else {
            if ((kDown & KEY_UP) && !games.empty()) {
                cursor = (cursor - 1 + (int)games.size()) % (int)games.size();
                statusMsg.clear();
                renderUI(games, cursor, confirmDelete, statusMsg);
            } else if ((kDown & KEY_DOWN) && !games.empty()) {
                cursor = (cursor + 1) % (int)games.size();
                statusMsg.clear();
                renderUI(games, cursor, confirmDelete, statusMsg);
} else if ((kDown & KEY_L) && !games.empty()) {
cursor = std::max(0, cursor - 11);
statusMsg.clear();
renderUI(games, cursor, confirmDelete, statusMsg);
} else if ((kDown & KEY_R) && !games.empty()) {
cursor = std::min((int)games.size() - 1, cursor + 11);
statusMsg.clear();
renderUI(games, cursor, confirmDelete, statusMsg);
            } else if ((kDown & KEY_A) && !games.empty()) {
                statusMsg = "Launching...";
                renderUI(games, cursor, confirmDelete, statusMsg);
                gspWaitForVBlank();

                // 先释放 am 服务，防止占用句柄干扰目标游戏启动
                if (R_SUCCEEDED(amRes)) {
                    amExit();
                    amRes = -1;
                }

                if (launchTitle(games[cursor].titleId, statusMsg)) {
                    // 关键修复：绝对不要在这里 break！
                    // 让程序继续空转等待 aptMainLoop() 接收到系统跳转信号后自然返回 false 退出
                    while (aptMainLoop()) {
                        gspWaitForVBlank();
                    }
                    break;
                } else {
                    // 若跳转失败，重新初始化 am 服务并显示错误
                    amRes = amInit();
                    renderUI(games, cursor, confirmDelete, statusMsg);
                }
            }
 else if ((kDown & KEY_X) && !games.empty()) {
// 按 X 键进入删除确认
confirmDelete = true;
statusMsg.clear();
renderUI(games, cursor, confirmDelete, statusMsg);
}
}
gspWaitForVBlank();
}
if (R_SUCCEEDED(amRes)) amExit();
gfxExit();
return 0;
}
