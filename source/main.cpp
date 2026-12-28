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
static std::string g_ptmStatus = "";

std::vector<GameEntry> loadRecentGames() {
    std::vector<GameEntry> result;
    auto customNames = loadCustomNames();
    std::unordered_map<u64, GameEntry> installedMap;
    std::vector<u64> installedOrder;

    // 1. 获取当前 SD 卡上所有已安装的普通游戏 (00040000xxxxxxxx)
    u32 count = 0;
    if (R_SUCCEEDED(AM_GetTitleCount(MEDIATYPE_SD, &count)) && count > 0) {
        std::vector<u64> tids(count);
        u32 readCount = 0;
        if (R_SUCCEEDED(AM_GetTitleList(&readCount, MEDIATYPE_SD, count, tids.data()))) {
            for (u32 i = 0; i < readCount; ++i) {
                u64 tid = tids[i];
                if ((tid >> 32) == 0x00040000ULL) {
                    std::string tidStr = formatTitleId(tid);
                    std::string dispName = customNames.count(tidStr) ? customNames[tidStr] : tidStr;
                    installedMap[tid] = { tid, tidStr, dispName };
                    installedOrder.push_back(tid);
                }
            }
        }
    }

    std::unordered_set<u64> addedSet;
    int matchedPlayCount = 0;

    // 2. 先获取环形游玩日志的真实起点 startIndex，再循环读取到最新一条记录
    Result ptmRes = ptmPlaysInit();
    if (R_SUCCEEDED(ptmRes)) {
        std::vector<u64> allHistoryTids;
        s32 startIndex = 0;
        Result startRes = PTMPLAYS_GetPlayHistoryStart(&startIndex);

        if (R_SUCCEEDED(startRes)) {
            const s32 batchSize = 64;
            std::vector<PtmPlayEvent> events(batchSize);

            while (true) {
                s32 endIndex = 0;
                Result r = PTMPLAYS_GetPlayHistory(&endIndex, events.data(), startIndex, batchSize);
                if (R_FAILED(r) || endIndex == startIndex) {
                    break;
                }
                // 计算环形缓冲区本次实际读取的条数
                s32 fetched = (endIndex > startIndex) ? (endIndex - startIndex) : batchSize;
                for (s32 i = 0; i < fetched; ++i) {
                    const u32* dwords = (const u32*)(&events[i]);
                    size_t dwordCount = sizeof(PtmPlayEvent) / sizeof(u32);
                    for (size_t d = 1; d < dwordCount; ++d) {
                        if (dwords[d] == 0x00040000U) {
                            u64 tid = ((u64)dwords[d] << 32) | (u64)dwords[d - 1];
                            allHistoryTids.push_back(tid);
                            break;
                        }
                    }
                }
                startIndex = endIndex;
                if (fetched < batchSize) {
                    break;
                }
            }
        }
        ptmPlaysExit();

        // 从日志最末尾（最新一次游玩）倒序遍历，将匹配到的已安装游戏排在最前面
        for (int i = (int)allHistoryTids.size() - 1; i >= 0; --i) {
            u64 tid = allHistoryTids[i];
            if (installedMap.count(tid) && !addedSet.count(tid)) {
                result.push_back(installedMap[tid]);
                addedSet.insert(tid);
                matchedPlayCount++;
            }
        }

        if (R_FAILED(startRes)) {
            char buf[32];
            snprintf(buf, sizeof(buf), "StErr:%08lX", startRes);
            g_ptmStatus = std::string(buf);
        } else {
            g_ptmStatus = "Play:" + std::to_string(matchedPlayCount) + "/" + std::to_string(allHistoryTids.size());
        }
    } else {
        char buf[32];
        snprintf(buf, sizeof(buf), "NoPTM:%08lX", ptmRes);
        g_ptmStatus = std::string(buf);
    }

    // 3. 从未启动过的游戏，按安装顺序从新到旧补充在列表后半部分
    for (int i = (int)installedOrder.size() - 1; i >= 0; --i) {
        u64 tid = installedOrder[i];
        if (!addedSet.count(tid)) {
            result.push_back(installedMap[tid]);
            addedSet.insert(tid);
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
