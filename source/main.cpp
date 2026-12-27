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

static const int SCREEN_W   = 400;
static const int SCREEN_H   = 240;
static const int FONT_SCALE = 2;
static const int CHAR_W     = 8 * FONT_SCALE;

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

// 3DS GPU 8x8 像素块 Morton Z-Order 查表（用于解码 SMDH 24x24 彩色图标）
static const u8 MORTON_LUT[64] = {
    0,  1,  4,  5, 16, 17, 20, 21,
    2,  3,  6,  7, 18, 19, 22, 23,
    8,  9, 12, 13, 24, 25, 28, 29,
   10, 11, 14, 15, 26, 27, 30, 31,
   32, 33, 36, 37, 48, 49, 52, 53,
   34, 35, 38, 39, 50, 51, 54, 55,
   40, 41, 44, 45, 56, 57, 60, 61,
   42, 43, 46, 47, 58, 59, 62, 63,
};

struct GameEntry {
    u64 titleId;
    std::string titleIdStr;
    std::string name;
    bool hasIcon;
    u16 icon24[24 * 24]; // 原始 RGB565 24x24 图标数据
};

// 将 24x24 RGB565 彩色图标渲染到屏幕指定坐标
void drawGameIcon24(u8* fb, int x, int y, const u16* iconData) {
    int offset = 0;
    for (int by = 0; by < 24; by += 8) {
        for (int bx = 0; bx < 24; bx += 8) {
            for (int i = 0; i < 64; ++i) {
                int dx = MORTON_LUT[i] & 7;
                int dy = MORTON_LUT[i] >> 3;
                int px = x + bx + dx;
                int py = y + by + dy;
                u16 rgb565 = iconData[offset++];
                if (px >= 0 && px < SCREEN_W && py >= 0 && py < SCREEN_H) {
                    u8 r = ((rgb565 >> 11) & 0x1F) * 255 / 31;
                    u8 g = ((rgb565 >> 5)  & 0x3F) * 255 / 63;
                    u8 b = (rgb565 & 0x1F) * 255 / 31;
                    int idx = (px * SCREEN_H + (SCREEN_H - 1 - py)) * 3;
                    fb[idx + 0] = b;
                    fb[idx + 1] = g;
                    fb[idx + 2] = r;
                }
            }
        }
    }
}

std::string utf16ToAscii(const u16* src, size_t maxLen) {
    std::string out;
    for (size_t i = 0; i < maxLen && src[i] != 0; ++i) {
        u16 ch = src[i];
        if (ch == '\n' || ch == '\r') out += ' ';
        else if (ch >= 0x20 && ch <= 0x7E) out += (char)ch;
    }
    size_t s = out.find_first_not_of(' ');
    if (s == std::string::npos) return "";
    size_t e = out.find_last_not_of(' ');
    return out.substr(s, e - s + 1);
}

// 读取可选的 sdmc:/3ds/titles.txt 自定义名称表 (格式: 000400000018EA00=Game Name)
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

// 同时提取 SMDH 图标与标题
void fetchSmdhInfo(GameEntry& entry, const std::unordered_map<std::string, std::string>& customNames) {
    entry.hasIcon = false;
    auto it = customNames.find(entry.titleIdStr);
    if (it != customNames.end()) {
        entry.name = it->second;
    }

    // 标准 3DS SMDH 文件路径二进制描述 (Type=2, "icon" ASCII小端 = 0x6E6F6369)
    u32 archData[3] = {
        (u32)(entry.titleId & 0xFFFFFFFF),
        (u32)((entry.titleId >> 32) & 0xFFFFFFFF),
        MEDIATYPE_SD
    };
    FS_Path archPath = { PATH_BINARY, sizeof(archData), archData };

    // 2 = ExeFS 分区标志，后接 16 字节对齐的文件名 "icon"
    u32 fileData[5] = { 2, 0x6E6F6369, 0, 0, 0 };
    FS_Path filePath = { PATH_BINARY, sizeof(fileData), fileData };


    Handle fh = 0;
    if (R_FAILED(FSUSER_OpenFileDirectly(&fh, ARCHIVE_SAVEDATA_AND_CONTENT, archPath, filePath, FS_OPEN_READ, 0))) {
        if (entry.name.empty()) entry.name = entry.titleIdStr;
        return;
    }

    // 完整 SMDH 大小为 0x36C0 字节: 0x2040 处为 24x24 图标 (1152字节)
    static u8 smdh[0x36C0];
    u32 bytesRead = 0;
    Result res = FSFILE_Read(fh, &bytesRead, 0, smdh, sizeof(smdh));
    FSFILE_Close(fh);

    if (R_SUCCEEDED(res) && bytesRead >= 0x24C0 && memcmp(smdh, "SMDH", 4) == 0) {
        memcpy(entry.icon24, smdh + 0x2040, sizeof(entry.icon24));
        entry.hasIcon = true;

        if (entry.name.empty()) {
            // 优先扫描英文(1)、日文(0)、欧洲语言中的可显示名称
            int langs[] = { 1, 0, 2, 3, 4, 5, 11, 6 };
            for (int l : langs) {
                const u16* shortTitle = (const u16*)(smdh + 0x08 + l * 0x200);
                std::string ascii = utf16ToAscii(shortTitle, 0x40);
                if (!ascii.empty()) {
                    entry.name = ascii;
                    break;
                }
            }
        }
    }

    if (entry.name.empty()) {
        entry.name = entry.titleIdStr;
    }
}

std::string formatTitleId(u64 tid) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%016llX", (unsigned long long)tid);
    return std::string(buf);
}

std::vector<GameEntry> loadRecentGames() {
    std::vector<GameEntry> result;
    auto customNames = loadCustomNames();
    std::unordered_map<u64, GameEntry> installedMap;
    std::vector<u64> installedOrder;

    u32 count = 0;
    if (R_SUCCEEDED(AM_GetTitleCount(MEDIATYPE_SD, &count)) && count > 0) {
        std::vector<u64> tids(count);
        u32 readCount = 0;
        if (R_SUCCEEDED(AM_GetTitleList(&readCount, MEDIATYPE_SD, count, tids.data()))) {
            for (u32 i = 0; i < readCount; ++i) {
                u64 tid = tids[i];
                if ((tid >> 32) == 0x00040000ULL) {
                    GameEntry ge;
                    ge.titleId = tid;
                    ge.titleIdStr = formatTitleId(tid);
                    fetchSmdhInfo(ge, customNames);
                    installedMap[tid] = ge;
                    installedOrder.push_back(tid);
                }
            }
        }
    }

    std::unordered_set<u64> addedSet;
    if (R_SUCCEEDED(ptmPlaysInit())) {
        const s32 maxEvents = 1000;
        std::vector<PtmPlayEvent> events(maxEvents);
        s32 outEndIndex = 0;
        if (R_SUCCEEDED(PTMPLAYS_GetPlayHistory(&outEndIndex, events.data(), 0, maxEvents)) && outEndIndex > 0) {
            s32 validCount = std::min(outEndIndex, maxEvents);
            for (s32 i = validCount - 1; i >= 0; --i) {
                u64 tid = *(const u64*)(&events[i]);
                if (installedMap.count(tid) && !addedSet.count(tid)) {
                    result.push_back(installedMap[tid]);
                    addedSet.insert(tid);
                }
            }
        }
        ptmPlaysExit();
    }

    for (int i = (int)installedOrder.size() - 1; i >= 0; --i) {
        u64 tid = installedOrder[i];
        if (!addedSet.count(tid)) {
            result.push_back(installedMap[tid]);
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
    drawBigText(fb, 12, 6, headerBuf, COL_CYAN);
    drawRect(fb, 10, 26, 380, 2, COL_GRAY);

    if (games.empty()) {
        drawBigText(fb, 20, 90, "No SD Games Found.", COL_GRAY);
    } else {
        // 每行高度 28px（容纳 24x24 彩色游戏图标），同屏显示 5 行
        int maxVisible = 5;
        int startIdx = 0;
        if (cursor >= maxVisible) startIdx = cursor - maxVisible + 1;
        int endIdx = std::min((int)games.size(), startIdx + maxVisible);

        int rowY = 32;
for (int i = startIdx; i < endIdx; ++i) {
bool isSelected = (i == cursor);
if (isSelected) {
drawRect(fb, 8, rowY - 2, 384, 28, confirmDelete ? COL_WARN_BG : COL_SEL_BG);
drawBigText(fb, 10, rowY + 4, ">", COL_YELLOW);
}
// 绘制 24x24 游戏彩色图标 (X = 28)
if (games[i].hasIcon) {
drawGameIcon24(fb, 28, rowY, games[i].icon24);
} else {
drawRect(fb, 28, rowY, 24, 24, COL_GRAY);
}
// 绘制游戏标题 (X = 58，最多显示 20 个大字)
std::string dispName = games[i].name;
if (dispName.size() > 20) dispName = dispName.substr(0, 20);
drawBigText(fb, 58, rowY + 4, dispName, isSelected ? COL_YELLOW : COL_WHITE);
rowY += 28;
}
}
drawRect(fb, 10, 174, 380, 2, COL_GRAY);
if (confirmDelete && !games.empty()) {
drawBigText(fb, 12, 180, "ID:" + games[cursor].titleIdStr, COL_YELLOW);
drawBigText(fb, 12, 206, "[X]CONFIRM DEL  [B]Cancel", COL_RED);
} else {
if (!games.empty()) {
drawBigText(fb, 12, 180, "ID:" + games[cursor].titleIdStr, COL_GRAY);
}
if (!statusMsg.empty()) {
drawBigText(fb, 12, 206, statusMsg, COL_GREEN);
} else {
drawBigText(fb, 12, 206, "[A]Delete  [START]Exit", COL_WHITE);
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
} else if ((kDown & KEY_A) && !games.empty()) {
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
