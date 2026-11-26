#include "TestFramework.h"
#include "Rendering/Viewports/ViewTransform2D.h"

using namespace ls;

TEST(ViewCenterMapsToViewportCenter) {
    ViewTransform2D v; v.centerZ = 10; v.centerY = -5;
    P2 s = v.WorldToScreen({10, -5}, {400, 300});
    CHECK_NEAR(s.x, 400.0, 1e-9); CHECK_NEAR(s.y, 300.0, 1e-9);
}

TEST(YAxisIsFlipped) {
    ViewTransform2D v; v.pixelsPerMm = 2.0;
    P2 up = v.WorldToScreen({0, 10}, {0, 0});     // +10 mm up -> 20 px UP (smaller screen y)
    CHECK_NEAR(up.y, -20.0, 1e-9);
}

TEST(WorldScreenRoundTrip) {
    ViewTransform2D v; v.centerZ = 3.3; v.centerY = 7.1; v.pixelsPerMm = 6.5;
    P2 w{12.5, -4.25};
    P2 back = v.ScreenToWorld(v.WorldToScreen(w, {640, 360}), {640, 360});
    CHECK_NEAR(back.x, w.x, 1e-9); CHECK_NEAR(back.y, w.y, 1e-9);
}

TEST(ZoomKeepsPointUnderCursorFixed) {
    ViewTransform2D v;
    P2 vc{500, 400}, cursor{700, 250};
    P2 before = v.ScreenToWorld(cursor, vc);
    v.ZoomAt(cursor, vc, 1.7);
    P2 after = v.ScreenToWorld(cursor, vc);
    CHECK_NEAR(before.x, after.x, 1e-9); CHECK_NEAR(before.y, after.y, 1e-9);
}

TEST(PanMovesSceneWithMouse) {
    ViewTransform2D v;
    P2 vc{0, 0};
    P2 before = v.WorldToScreen({5, 5}, vc);
    v.PanByPixels({10, 0});
    P2 after = v.WorldToScreen({5, 5}, vc);
    CHECK_NEAR(after.x - before.x, 10.0, 1e-9);
}
