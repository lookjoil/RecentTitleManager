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

// 1.5倍适中字体 (12x12 像素)：比原生 8x8 清晰，同时一屏能显示 11 行、每行 30 字符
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
    std::string productCode;
    std::string name;
};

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

// 读取可选的 sdmc:/3ds/titles.txt 自定义名称映射 (格式: 000400000018EA00=One Piece)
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

// 使用标准 ARCHIVE_USER_SAVEDATA 之外的 ARCHIVE_SAVEDATA_AND_CONTENT + PATH_ASCII("/icon") 读取游戏名称
void fetchGameTitle(GameEntry& entry, const std::unordered_map<std::string, std::string>& customNames) {
    // 1. 先检查自定义 titles.txt
    auto it = customNames.find(entry.titleIdStr);
    if (it != customNames.end()) {
        entry.name = it->second;
        return;
    }

    // 2. 通过 AM 获取产品编号 (如 CTR-P-AREJ) 作为兜底识别标识
    char prodCode[16] = {0};
    if (R_SUCCEEDED(AM_GetTitleProductCode(MEDIATYPE_SD, entry.titleId, prodCode)) && prodCode[0] != 0) {
        entry.productCode = std::string(prodCode);
    }

    // 3. 以标准 ASCII 路径 "/icon" 读取 SMDH 标题
    u32 archData[3] = {
        (u32)(entry.titleId & 0xFFFFFFFF),
        (u32)((entry.titleId >> 32) & 0xFFFFFFFF),
        MEDIATYPE_SD
    };
    FS_Path archPath = { PATH_BINARY, sizeof(archData), archData };

    FS_Archive archive = 0;
    if (R_SUCCEEDED(FSUSER_OpenArchive(&archive, ARCHIVE_SAVEDATA_AND_CONTENT, archPath))) {
        Handle fh = 0;
        if (R_SUCCEEDED(FSUSER_OpenFile(&fh, archive, fsMakePath(PATH_ASCII, "/icon"), FS_OPEN_READ, 0))) {
            static u8 smdh[0x2010];
            u32 bytesRead = 0;
            if (R_SUCCEEDED(FSFILE_Read(fh, &bytesRead, 0, smdh, sizeof(smdh))) &&
                bytesRead >= 0x2010 && memcmp(smdh, "SMDH", 4) == 0) {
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
            FSFILE_Close(fh);
        }
        FSUSER_CloseArchive(archive);
    }

    // 4. 若为纯中文汉化版导致 SMDH 无 ASCII 字符，则显示 "[CTR-P-XXXX] 00040000..."
    if (entry.name.empty()) {
        if (!entry.productCode.empty()) {
            entry.name = "[" + entry.productCode + "] " + entry.titleIdStr.substr(8);
        } else {
            entry.name = entry.titleIdStr;
        }
    }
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
                    fetchGameTitle(ge, customNames);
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

    // 顶部标题栏 (Y = 4)
    char headerBuf[40];
    snprintf(headerBuf, sizeof(headerBuf), "Recent Games (%d/%d)", games.empty() ? 0 : cursor + 1, (int)games.size());
    drawMedText(fb, 10, 4, headerBuf, COL_CYAN);
    drawRect(fb, 8, 19, 384, 1, COL_GRAY);

    // 列表区域 (Y = 23 起，每行高 15px，同屏清晰显示 11 款游戏)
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

            // 每行最多显示 30 个适中字体字符
            std::string dispName = games[i].name;
            if (dispName.size() > 30) dispName = dispName.substr(0, 30);
            drawMedText(fb, 26, rowY, dispName, isSelected ? COL_YELLOW : COL_WHITE);

            rowY += 15;
        }
    }

    // 底部信息与操作栏 (Y = 192 起)
    drawRect(fb, 8, 191, 384, 1, COL_GRAY);

    if (confirmDelete && !games.empty()) {
        drawMedText(fb, 10, 196, "ID:" + games[cursor].titleIdStr, COL_YELLOW);
drawMedText(fb, 10, 214, "[X]CONFIRM DELETE   [B]Cancel", COL_RED);
} else {
if (!games.empty()) {
std::string info = "ID:" + games[cursor].titleIdStr;
if (!games[cursor].productCode.empty()) {
info += " (" + games[cursor].productCode + ")";
}
drawMedText(fb, 10, 196, info, COL_GRAY);
}
if (!statusMsg.empty()) {
drawMedText(fb, 10, 214, statusMsg, COL_GREEN);
} else {
drawMedText(fb, 10, 214, "[A]Del [L/R]Page [START]Exit", COL_WHITE);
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
