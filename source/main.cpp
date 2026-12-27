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

// ================= 2倍大字 (16x16 像素) 直接帧缓冲渲染引擎 =================
static const int SCREEN_W   = 400;
static const int SCREEN_H   = 240;
static const int FONT_SCALE = 2;
static const int CHAR_W     = 8 * FONT_SCALE;

struct Color {
    u8 r, g, b;
};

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
    for (int i = 0; i < SCREEN_W * SCREEN_H; ++i) {
        fb[i * 3 + 0] = c.b;
        fb[i * 3 + 1] = c.g;
        fb[i * 3 + 2] = c.r;
    }
}

void drawRect(u8* fb, int x, int y, int w, int h, Color c) {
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

void drawBigChar(u8* fb, int x, int y, char ch, Color c) {
    const u8* glyph = default_font_bin + ((unsigned char)ch) * 8;
    for (int row = 0; row < 8; ++row) {
        u8 bits = glyph[row];
        for (int col = 0; col < 8; ++col) {
            if (bits & (1 << (7 - col))) {
                drawRect(fb, x + col * FONT_SCALE, y + row * FONT_SCALE, FONT_SCALE, FONT_SCALE, c);
            }
        }
    }
}

void drawBigText(u8* fb, int x, int y, const std::string& text, Color c) {
    int curX = x;
    for (char ch : text) {
        if (curX + CHAR_W > SCREEN_W) break;
        drawBigChar(fb, curX, y, ch, c);
        curX += CHAR_W;
    }
}
// =========================================================================

struct GameEntry {
    u64 titleId;
    std::string titleIdStr;
    std::string name;
    bool recentlyPlayed;
};

std::string utf16ToAscii(const u16* src, size_t maxLen) {
    std::string out;
    for (size_t i = 0; i < maxLen && src[i] != 0; ++i) {
        u16 ch = src[i];
        if (ch == '\n' || ch == '\r') {
            out += ' ';
        } else if (ch >= 0x20 && ch <= 0x7E) {
            out += (char)ch;
        }
    }
    size_t s = out.find_first_not_of(' ');
    if (s == std::string::npos) return "";
    size_t e = out.find_last_not_of(' ');
    return out.substr(s, e - s + 1);
}

std::string fetchGameName(u64 titleId) {
    static const u32 pathData[3] = {
        MEDIATYPE_SD,
        (u32)(titleId & 0xFFFFFFFF),
        (u32)((titleId >> 32) & 0xFFFFFFFF)
    };
    FS_Path archPath = { PATH_BINARY, sizeof(pathData), pathData };

    static const u32 filePathData[5] = { 0, 0, 2, 0x6E6F6369, 0 }; // "icon"
    FS_Path filePath = { PATH_BINARY, sizeof(filePathData), filePathData };

    Handle fileHandle = 0;
    if (R_FAILED(FSUSER_OpenFileDirectly(&fileHandle, ARCHIVE_SAVEDATA_AND_CONTENT, archPath, filePath, FS_OPEN_READ, 0))) {
        return "";
    }

    u8 smdh[0x2010];
    u32 bytesRead = 0;
    Result res = FSFILE_Read(fileHandle, &bytesRead, 0, smdh, sizeof(smdh));
    FSFILE_Close(fileHandle);

    if (R_FAILED(res) || bytesRead < 0x2010 || memcmp(smdh, "SMDH", 4) != 0) {
        return "";
    }

    int langOrder[] = { 1, 0, 11, 6, 2, 3, 4, 5 };
    for (int lang : langOrder) {
        const u16* shortTitle = (const u16*)(smdh + 0x08 + lang * 0x200);
        std::string ascii = utf16ToAscii(shortTitle, 0x40);
        if (!ascii.empty()) {
            return ascii;
        }
    }
    return "";
}

std::string formatTitleId(u64 tid) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%016llX", (unsigned long long)tid);
    return std::string(buf);
}

// 3DS 系统游玩记录条目结构 (每个条目固定 24 字节: 8字节TitleID + 4字节时间戳 + 12字节附加数据)
struct RawPlayHistoryItem {
    u64 titleId;
    u32 timestamp;
    u32 unknown[3];
};

std::vector<GameEntry> loadRecentGames() {
    std::vector<GameEntry> result;
    std::unordered_map<u64, std::string> installedMap;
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
                    std::string name = fetchGameName(tid);
                    if (name.empty()) {
                        name = formatTitleId(tid);
                    }
                    installedMap[tid] = name;
                    installedOrder.push_back(tid);
                }
            }
        }
    }

    std::unordered_set<u64> addedSet;

    // 2. 通过 ptmPlaysInit() 读取系统底层最近游玩记录并按时间戳从新到旧排序
    if (R_SUCCEEDED(ptmPlaysInit())) {
        // 分配缓冲区读取最多 1000 条系统近期游玩记录
        const u32 maxEntries = 1000;
        std::vector<RawPlayHistoryItem> history(maxEntries);
        u32 actualEntries = 0;

        if (R_SUCCEEDED(PTMPLAYS_GetPlayHistory(maxEntries, history.data(), 0, &actualEntries)) && actualEntries > 0) {
            // 按 timestamp 降序排序（最近玩过的排最前面）
            std::sort(history.begin(), history.begin() + actualEntries,
                [](const RawPlayHistoryItem& a, const RawPlayHistoryItem& b) {
                    return a.timestamp > b.timestamp;
                });

            for (u32 i = 0; i < actualEntries; ++i) {
                u64 tid = history[i].titleId;
                if (installedMap.count(tid) && !addedSet.count(tid)) {
                    result.push_back({ tid, formatTitleId(tid), installedMap[tid], true });
                    addedSet.insert(tid);
                }
            }
        }
        ptmPlaysExit();
    }

    // 3. 将尚未游玩过（刚安装）的其余 SD 卡游戏按最近安装逆序补充到列表后面
    for (int i = (int)installedOrder.size() - 1; i >= 0; --i) {
        u64 tid = installedOrder[i];
        if (!addedSet.count(tid)) {
            result.push_back({ tid, formatTitleId(tid), installedMap[tid], false });
            addedSet.insert(tid);
        }
    }

    return result;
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
    u8* fb = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, nullptr, nullptr);
    clearScreen(fb, COL_BG);

    char headerBuf[32];
    snprintf(headerBuf, sizeof(headerBuf), "Recent Games (%d)", (int)games.size());
    drawBigText(fb, 12, 8, headerBuf, COL_CYAN);
    drawRect(fb, 10, 28, 380, 2, COL_GRAY);

    if (games.empty()) {
        drawBigText(fb, 20, 90, "No SD Games Found.", COL_GRAY);
    } else {
        int maxVisible = 6;
        int startIdx = 0;
        if (cursor >= maxVisible) {
            startIdx = cursor - maxVisible + 1;
        }
        int endIdx = std::min((int)games.size(), startIdx + maxVisible);

        int rowY = 36;
        for (int i = startIdx; i < endIdx; ++i) {
            bool isSelected = (i == cursor);
            if (isSelected) {
                drawRect(fb, 10, rowY - 2, 380, 20, confirmDelete ? COL_WARN_BG : COL_SEL_BG);
                drawBigText(fb, 12, rowY, ">", COL_YELLOW);
            }

            std::string dispName = games[i].name;
            if (dispName.size() > 21) {
                dispName = dispName.substr(0, 21);
            }
            drawBigText(fb, 34, rowY, dispName, isSelected ? COL_YELLOW : COL_WHITE);
            rowY += 22;
        }
    }

    drawRect(fb, 10, 172, 380, 2, COL_GRAY);

    if (confirmDelete && !games.empty()) {
        drawBigText(fb, 12, 178, "ID:" + games[cursor].titleIdStr, COL_YELLOW);
        drawBigText(fb, 12, 204, "[X]CONFIRM DEL  [B]Cancel", COL_RED);
    } else {
        if (!games.empty()) {
            drawBigText(fb, 12, 178, "ID:" + games[cursor].titleIdStr, COL_GRAY);
        }
        if (!statusMsg.empty()) {
            drawBigText(fb, 12, 204, statusMsg, COL_GREEN);
        } else {
            drawBigText(fb, 12, 204, "[A]Delete  [START]Exit", COL_WHITE);
        }
    }

    gfxFlushBuffers();
    gfxSwapBuffers();
}

int main(int argc, char* argv[]) {
    gfxInitDefault();
    gfxSetDoubleBuffering(GFX_TOP, true);

    Result amRes = amInit();

    std::vector<GameEntry> games;
    std::string statusMsg = "";
    if (R_SUCCEEDED(amRes)) {
        games = loadRecentGames();
    } else {
        statusMsg = "amInit failed!";
    }

    int cursor = 0;
    bool confirmDelete = false;

    renderUI(games, cursor, confirmDelete, statusMsg);

    while (aptMainLoop()) {
        hidScanInput();
        u32 kDown = hidKeysDown();

        if (kDown & KEY_START) {
            break;
        }

        if (confirmDelete) {
            if (kDown & KEY_X) {
                if (!games.empty() && deleteTitleAndTicket(games[cursor].titleId, statusMsg)) {
                    games.erase(games.begin() + cursor);
                    if (cursor >= (int)games.size() && cursor > 0) {
                        cursor--;
}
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
} else if ((kDown & KEY_A) && !games.empty()) {
confirmDelete = true;
statusMsg.clear();
renderUI(games, cursor, confirmDelete, statusMsg);
}
}
gspWaitForVBlank();
}
if (R_SUCCEEDED(amRes)) {
amExit();
}
gfxExit();
return 0;
}
