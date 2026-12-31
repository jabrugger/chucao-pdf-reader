#include "../src/document-layout.h"
#include "../src/text-geometry.h"
#include <cstdio>
#include <string>
#include <stdexcept>

void Check(bool condition, const char* message) { if (!condition) throw std::runtime_error(message); }
int main() {
    try {
        DocumentLayout layout;
        layout.Reset(0); layout.Rebuild(1000, 0);
        Check(layout.PageAt(0) == 0, "empty layout");
        layout.Reset(3); layout.Rebuild(1000, 0);
        Check(layout.PageAt(-100) == 0 && layout.PageAt(layout.Total()) == 2, "document bounds");
        Check(layout.PageAt(layout.Top(1)) == 1, "page boundary");
        auto oldHeight = layout.Height(1);
        layout.Learn(0, 600, 400); layout.Learn(1, 300, 900); layout.Rebuild(1000, 0);
        Check(layout.Height(1) > oldHeight && layout.Height(2) == layout.Height(0), "mixed sizes and estimates");
        Check(layout.Width(0) == layout.Width(1), "fit width");
        Check(layout.MaxHorizontal(1000) == 0 && layout.Left(0, 1000) >= DocumentLayout::Gap, "fit horizontal bounds");
        auto position = layout.Top(1) + layout.Height(1) / 3;
        double fraction = (position - layout.Top(1)) / static_cast<double>(layout.Height(1));
        layout.Rebuild(1000, 2);
        Check(layout.MaxHorizontal(1000) > 0, "zoom horizontal overflow");
        int extent = layout.HorizontalExtent(1000);
        for (int i = 0; i < layout.Count(); ++i) {
            Check(layout.Left(i, 1000) >= DocumentLayout::Gap, "left edge reachable");
            Check(layout.Left(i, 1000, layout.MaxHorizontal(1000)) + layout.Width(i) <= 1000 - DocumentLayout::Gap, "right edge reachable");
            Check(layout.Left(i, 1000) * 2 + layout.Width(i) >= extent - 1, "mixed pages centered");
        }
        auto restored = layout.Top(1) + static_cast<std::int64_t>(fraction * layout.Height(1));
        Check(layout.PageAt(restored) == 1, "zoom anchor page");
        Check(std::abs((restored-layout.Top(1))/static_cast<double>(layout.Height(1))-fraction) < 0.001, "zoom anchor fraction");
        layout.Reset(200000); layout.Learn(0, 1, 10000000); layout.Rebuild(1000, 0);
        Check(layout.Total() > 2147483647LL, "64-bit scroll extent");
        Check(layout.PageAt(layout.Top(199999)) == 199999, "last page in large layout");
        Check(layout.Width(0) * static_cast<long long>(layout.Height(0)) <= 12000000, "bitmap bound");
        DocumentLayout fits; fits.Reset(1); fits.Learn(0, 612, 792);
        auto near = [](int value, int expected) { return std::abs(value - expected) <= 1; };
        fits.Rebuild(1000, 800, 0, ZoomMode::FitWidth); Check(near(fits.Width(0), 936) && near(fits.Height(0), 1211), "fit width page");
        fits.Rebuild(1000, 800, 0, ZoomMode::FitHeight); Check(near(fits.Width(0), 568) && near(fits.Height(0), 736), "fit height page");
        fits.Rebuild(1000, 800, 0, ZoomMode::FitPage); Check(near(fits.Width(0), 568) && near(fits.Height(0), 736), "fit whole page");
        fits.Rebuild(1600, 800, 0, ZoomMode::TwoThirds);
        Check(near(fits.Height(0), 1164), "initial zoom shows two thirds of a portrait page");
        fits.Rebuild(600, 800, 0, ZoomMode::TwoThirds);
        Check(near(fits.Width(0), 536) && fits.MaxHorizontal(600) == 0, "initial zoom fits narrow windows");
        fits.Learn(0, 792, 400); fits.Rebuild(1600, 800, 0, ZoomMode::TwoThirds);
        Check(near(fits.Width(0), 1536) && fits.MaxHorizontal(1600) == 0, "initial zoom fits landscape pages");
        fits.Learn(0, 612, 792);
        fits.Rebuild(1000, 800, 2, ZoomMode::Manual); Check(near(fits.Width(0), 1224) && near(fits.Height(0), 1584), "manual zoom");
        Check(std::abs(fits.Scale(0) - 2) < 1e-9, "manual scale");
        Check(std::abs(fits.Scale(1) - 0) < 1e-9, "out-of-range scale");
        // Large pages follow the zoom; only their bitmaps are limited.
        DocumentLayout large; large.Reset(2); large.Learn(0, 2384, 3370); large.Learn(1, 595, 842);
        large.Rebuild(1000, 800, 4, ZoomMode::Manual);
        Check(large.Width(0) == 9536 && large.Height(0) == 13480 && large.Oversize(0), "A0 at 400 % keeps its real size");
        Check(large.Width(1) == 2380 && !large.Oversize(1), "A4 at 400 % still fits in one bitmap");
        auto preview = ScreenRenderSize(2384, 3370, 4);
        Check(preview.width * static_cast<long long>(preview.height) <= 4000000, "oversize page keeps a bounded preview");
        auto exact = ScreenRenderSize(595, 842, 4);
        Check(exact.width == 2380 && exact.height == 3368, "normal pages render exactly");
        PixelRect visible{4000, 6000, 1900, 1000};
        auto region = DetailRegion(RequiredDetail(visible), 9536, 13480);
        Check(region.Contains(visible) && region.left < visible.left && region.top < visible.top &&
            static_cast<double>(region.width) * region.height <= DetailPixelLimit, "detail covers the view with a bounded margin");
        auto corner = DetailRegion(RequiredDetail({0, 0, 1900, 1000}), 9536, 13480);
        Check(corner.left == 0 && corner.top == 0 && corner.Contains({0, 0, 1900, 1000}), "detail stays inside the page");
        auto wall = RequiredDetail({0, 0, 7680, 4320});
        auto wallRegion = DetailRegion(wall, 9536, 13480);
        Check(wallRegion.Contains(wall) && static_cast<double>(wallRegion.width) * wallRegion.height <= DetailPixelLimit, "8K viewport stays inside the budget");
        Check(RequiredDetail({}).Empty() && DetailRegion({}, 10, 10).Empty(), "nothing visible, nothing to render");
        std::vector<TextBox> boxes{{.1, .1, .2, .2}, {.21, .1, .3, .2}, {}, {.1, .3, .2, .4}};
        Check(NearestCharacter(boxes, .25, .15, 1) == 1, "character hit");
        Check(NearestCharacter(boxes, .15, .35, 1) == 3, "line hit");
        Check(NearestCharacter({}, .1, .1, 1) == -1, "empty text page");
        Check(SelectionBoxes(boxes, 0, 3).size() == 2, "line selection merging");
        Check(SelectionBoxes(boxes, 3, 1).empty(), "empty selection interval");
        std::u32string sample = U"Chucao café\r\nSegunda línea";
        std::vector<unsigned int> text(sample.begin(), sample.end());
        int first = 0, last = 0;
        TextGeometry::MultiClickRange(text, 2, 1, first, last);
        Check(first == 0 && last == 5, "double click selects the word");
        TextGeometry::MultiClickRange(text, 8, 1, first, last);
        Check(first == 7 && last == 10, "accented word stays together");
        TextGeometry::MultiClickRange(text, 2, 2, first, last);
        Check(first == 0 && last == 10, "triple click selects the line");
        TextGeometry::MultiClickRange(text, 13, 2, first, last);
        Check(first == 13 && last == 25, "second line range");
        TextGeometry::MultiClickRange(text, 6, 1, first, last);
        Check(first == 6 && last == 6, "click on a space selects it");
        std::puts("layout: bounds, mixed pages, fit modes, estimates, zoom anchor and 64-bit extent OK"); return 0;
    } catch (const std::exception& error) { std::fprintf(stderr, "%s\n", error.what()); return 1; }
}
