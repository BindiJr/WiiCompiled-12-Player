// The 8/12-player TV screen's board, drawn with ImGui over the game picture; moved out of settings_overlay.cpp
// (doc 79 C4). The data comes from eight_view_mode.cpp (EightViewGetTvBoard).
#include "settings_overlay.h"
#include "settings_overlay_internal.h"
#include "aurora_events.h"
#include "hle/eight_view_tv_board.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>

namespace settings_overlay {
using namespace detail;

// The 8-player TV screen's broadcast graphics (docs/8-player/22-tv-director-ideas.md, idea 5): a
// timing tower down the left of the TV cell, a LIVE bug and a lower third for each new shot. The
// data comes from eight_view_mode.cpp (EightViewGetTvBoard); this only draws.
static ImU32 TvPlayerColour(uint8_t player, float alpha = 1.0f) {
    // Colour A of players 1-8 (docs/8-player/11-player-colours.md).
    static constexpr uint8_t kRgb[8][3] = {{255, 255, 0}, {0, 111, 255}, {255, 0, 0},    {0, 186, 0},
                                           {150, 70, 255}, {150, 90, 40}, {0, 190, 160}, {190, 195, 205}};
    if (player < 1 || player > 8) {
        return IM_COL32(110, 110, 120, static_cast<int>(alpha * 255));
    }
    const uint8_t* c = kRgb[player - 1];
    return IM_COL32(c[0], c[1], c[2], static_cast<int>(alpha * 255));
}
void DrawTvBoard() {
    EightViewTvBoard board;
    if (StartupScreenVisible() || !EightViewGetTvBoard(board)) {
        return;
    }
    // Where the game picture sits in the window (dynamic_aspect.cpp's viewport policies).
    const ImGuiIO& io = ImGui::GetIO();
    float px = 0.0f, py = 0.0f, pw = io.DisplaySize.x, ph = io.DisplaySize.y;
    if (g_forceAspect && pw > 0.0f && ph > 0.0f) {
        const float aspect = MkwWidescreenInUse() ? 16.0f / 9.0f : 4.0f / 3.0f;
        if (pw / ph > aspect) {
            px = (pw - ph * aspect) * 0.5f;
            pw = ph * aspect;
        } else {
            py = (ph - pw / aspect) * 0.5f;
            ph = pw / aspect;
        }
    }
    const ImVec2 cellMin(px + board.cellX * pw, py + board.cellY * ph);
    const ImVec2 cellMax(cellMin.x + board.cellW * pw, cellMin.y + board.cellH * ph);
    const float cellW = cellMax.x - cellMin.x, cellH = cellMax.y - cellMin.y;
    if (cellW < 40.0f || cellH < 40.0f) {
        return;
    }
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    ImFont* font = ImGui::GetFont();
    dl->PushClipRect(cellMin, cellMax, true);

    const float margin = std::max(4.0f, cellH * 0.03f);
    const float rowH = std::max(9.0f, std::min(cellH * 0.86f / 13.0f, cellH * 0.058f));
    const float fontSize = rowH * 0.74f;
    const auto text = [&](float x, float y, ImU32 colour, const char* s, float size) {
        dl->AddText(font, size, ImVec2(x, y), colour, s);
    };
    const auto textWidth = [&](const char* s, float size) {
        return font->CalcTextSizeA(size, FLT_MAX, 0.0f, s).x;
    };
    // Wide enough for "12 | P8 BDS  +99.9" without the interval touching the name.
    // The player tag column is as wide as the widest tag shown ("P8", or "P12" once players 10-12 race).
    bool twoDigitTags = false;
    for (uint32_t i = 0; i < board.rows && i < 12; ++i) {
        twoDigitTags = twoDigitTags || board.row[i].player >= 10;
    }
    const float tagW = textWidth(twoDigitTags ? "P12" : "P8", fontSize);
    const float towerW = std::max(rowH * 1.25f + rowH * 0.45f + tagW + rowH * 0.3f +
                                      textWidth("WWW", fontSize) + rowH * 0.6f + textWidth("LEADER", fontSize * 0.88f) +
                                      rowH * 0.3f,
                                  cellW * 0.27f);

    // The tower, unless the game's own result rows show the standings (eight_view_mode.cpp BuildTower).
    if (!board.nativeTower) {
        // Tower header: lap counter.
        float x = cellMin.x + margin, y = cellMin.y + margin;
        char header[32];
        if (board.stage >= 4) {
            std::snprintf(header, sizeof(header), "FINISH");
        } else if (board.stage < 2) {
            std::snprintf(header, sizeof(header), "GRID");
        } else if (board.laps != 0 && board.lap >= board.laps) {
            std::snprintf(header, sizeof(header), "FINAL LAP");
        } else if (board.laps != 0) {
            std::snprintf(header, sizeof(header), "LAP %u/%u", board.lap, board.laps);
        } else {
            std::snprintf(header, sizeof(header), "LAP %u", board.lap);
        }
        dl->AddRectFilled(ImVec2(x, y), ImVec2(x + towerW, y + rowH * 1.15f), IM_COL32(200, 16, 30, 235), rowH * 0.15f,
                          ImDrawFlags_RoundCornersTop);
        text(x + rowH * 0.35f, y + rowH * 0.2f, IM_COL32_WHITE, header, fontSize);
        y += rowH * 1.15f;

        // One row per racer: position, colour stripe, name, interval to the kart ahead.
        for (uint32_t i = 0; i < board.rows && i < 12; ++i) {
            const EightViewTvBoardRow& row = board.row[i];
            const ImVec2 a(x, y), b(x + towerW, y + rowH);
            const ImU32 bg = row.onTv ? IM_COL32(245, 245, 248, 235)
                                      : (i % 2 == 0 ? IM_COL32(14, 16, 24, 200) : IM_COL32(26, 28, 38, 200));
            const ImU32 fg = row.onTv ? IM_COL32(15, 15, 20, 255) : IM_COL32(240, 240, 245, 255);
            const ImU32 dim = row.onTv ? IM_COL32(70, 70, 80, 255) : IM_COL32(150, 150, 165, 255);
            dl->AddRectFilled(a, b, bg);
            char buf[16];
            std::snprintf(buf, sizeof(buf), "%u", row.position);
            const float posW = rowH * 1.25f;
            text(a.x + (posW - textWidth(buf, fontSize)) * 0.5f, a.y + rowH * 0.13f, fg, buf, fontSize);
            dl->AddRectFilled(ImVec2(a.x + posW, a.y + rowH * 0.12f), ImVec2(a.x + posW + rowH * 0.2f, b.y - rowH * 0.12f),
                              TvPlayerColour(row.player));
            float nx = a.x + posW + rowH * 0.45f;
            if (row.player != 0) {
                std::snprintf(buf, sizeof(buf), "P%u", row.player);
                text(nx, a.y + rowH * 0.13f, fg, buf, fontSize);
                nx += tagW + rowH * 0.3f;
                text(nx, a.y + rowH * 0.13f, dim, row.character, fontSize);
            } else {
                text(nx, a.y + rowH * 0.13f, dim, row.character, fontSize);
            }
            if (row.finished && board.stage >= 2) {
                std::snprintf(buf, sizeof(buf), "FIN");
            } else if (i == 0) {
                std::snprintf(buf, sizeof(buf), "%s", board.stage >= 2 ? "LEADER" : "");
            } else if (row.lapsBehind > 0) {
                std::snprintf(buf, sizeof(buf), "+%u LAP%s", row.lapsBehind, row.lapsBehind > 1 ? "S" : "");
            } else if (row.interval >= 0.0f && board.stage >= 2) {
                std::snprintf(buf, sizeof(buf), "+%.1f", row.interval);
            } else {
                buf[0] = '\0';
            }
            const float small = fontSize * 0.88f;
            text(b.x - rowH * 0.3f - textWidth(buf, small), a.y + rowH * 0.18f, dim, buf, small);
            y += rowH;
        }

    }

    // LIVE bug, top right (unless the game's own CtrlRaceLive is shown).
    if (!board.nativeLive) {
        const float size = fontSize * 0.9f;
        const float w = textWidth("LIVE", size) + rowH * 1.1f;
        const ImVec2 a(cellMax.x - margin - w, cellMin.y + margin), b(cellMax.x - margin, cellMin.y + margin + rowH);
        dl->AddRectFilled(a, b, IM_COL32(14, 16, 24, 190), rowH * 0.15f);
        dl->AddCircleFilled(ImVec2(a.x + rowH * 0.45f, a.y + rowH * 0.5f), rowH * 0.2f, IM_COL32(230, 30, 40, 255));
        text(a.x + rowH * 0.8f, a.y + rowH * 0.15f, IM_COL32_WHITE, "LIVE", size);
    }

    // Lower third: slides in at each new shot, stays ~4.5 s, slides out.
    constexpr float kIn = 14.0f, kHold = 270.0f, kOut = 14.0f;
    const float t = static_cast<float>(board.captionSteps);
    if (!board.nativeCaption && board.title[0] != '\0' && t < kIn + kHold + kOut) {
        float show = 1.0f;
        if (t < kIn) {
            show = t / kIn;
        } else if (t > kIn + kHold) {
            show = 1.0f - (t - kIn - kHold) / kOut;
        }
        show = 1.0f - (1.0f - show) * (1.0f - show) * (1.0f - show); // ease out
        const float titleSize = fontSize * 1.3f, subSize = fontSize * 0.95f;
        const float w = std::min(cellW - 2.0f * margin,
                                 std::max(textWidth(board.title, titleSize), textWidth(board.subtitle, subSize)) +
                                     rowH * 1.6f);
        const float h = titleSize + subSize + rowH * 0.7f;
        const float left = cellMin.x + margin - (1.0f - show) * (w + margin);
        const float top = cellMax.y - margin - h;
        dl->AddRectFilled(ImVec2(left, top), ImVec2(left + w, top + h), IM_COL32(14, 16, 24, 215), rowH * 0.12f);
        dl->AddRectFilled(ImVec2(left, top), ImVec2(left + rowH * 0.28f, top + h), TvPlayerColour(board.captionPlayer));
        text(left + rowH * 0.7f, top + rowH * 0.25f, IM_COL32_WHITE, board.title, titleSize);
        text(left + rowH * 0.7f, top + rowH * 0.35f + titleSize, IM_COL32(185, 188, 200, 255), board.subtitle, subSize);
    }
    dl->PopClipRect();
}
} // namespace settings_overlay
