#include "Core.h"

#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>

namespace {

constexpr int width = 1280, height = 720;
constexpr float pitch = .795f * height / 60;

void check(bool condition, const char* message) {
    if (condition) return;
    std::cerr << message << '\n';
    std::exit(EXIT_FAILURE);
}

bool equal(gf::RGBA a, gf::RGBA b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

template <class Test>
void eachCell(Test test) {
    for (int y = 0; y < 60; ++y) {
        for (int x = 0; x < 40; ++x) {
            test(.5f * width + (x - 19.5f) * pitch,
                 .425f * height + (y - 29.5f) * pitch);
        }
    }
}

int differences(const gf::Frame& first, const gf::Frame& second) {
    int count = 0;
    eachCell([&](float x, float y) {
        if (!equal(first.pixel(x, y, 1), second.pixel(x, y, 1))) ++count;
    });
    return count;
}

gf::RGBA solidImage(const void* context, float, float) {
    return *static_cast<const gf::RGBA*>(context);
}

gf::RGBA gradientImage(const void*, float u, float) {
    return {u, u, u, 1};
}

gf::RGBA lowerHalf(const void*, float, float v) {
    return {0, 0, 0, v >= .5f ? 1.f : 0.f};
}

gf::RGBA quadrantImage(const void* context, float u, float v) {
    check(u >= 0 && u < 1 && v >= 0 && v < 1, "Atlas sample stays inside the image");
    return static_cast<const gf::RGBA*>(context)[(u >= .5f) + 2 * (v >= .5f)];
}

} // namespace

int main() {
    gf::Settings settings;
    settings.transparent = true;
    const gf::Frame base(settings, width, height, 1.25);
    check(equal(base.pixel(0.5f, 0.5f, 1), {0, 0, 0, 0}), "Transparent paper");

    gf::Settings opaque = settings;
    opaque.transparent = false;
    const gf::Frame solid(opaque, width, height, 1.25);
    check(equal(solid.pixel(0.5f, 0.5f, 1), {0, 0, 0, 1}), "Opaque paper");
    int partial = 0;
    for (int y = 0; y < height; y += 3) {
        for (int x = 0; x < width; x += 3) {
            const auto ink = base.pixel(x + .5f, y + .5f, 1);
            const auto paper = solid.pixel(x + .5f, y + .5f, 1);
            check(ink.r == paper.r && ink.g == paper.g && ink.b == paper.b && paper.a == 1,
                  "Identical premultiplied RGB on black and transparent paper");
            check(ink.a >= 0 && ink.a <= 1 && ink.r <= ink.a && ink.g <= ink.a && ink.b <= ink.a,
                  "Default colors are premultiplied by coverage");
            if (ink.a > 0 && ink.a < 1) ++partial;
        }
    }
    check(partial > 0, "Antialiased edges");

    gf::Settings driven = settings;
    driven.drive = 1;
    const gf::Frame highDrive(driven, width, height, 1.25);
    int added = 0;
    std::array<bool, 4> usedColors{};
    eachCell([&](float x, float y) {
        const auto original = base.pixel(x, y, 1);
        const auto louder = highDrive.pixel(x, y, 1);
        check(original.a == 0 || louder.a > 0, "Higher drive preserves occupied cells");
        if (original.a == 0 && louder.a > 0) ++added;
        for (int i = 0; i < 4; ++i) {
            const auto& color = settings.colors[i];
            if (original.a > 0 &&
                equal(original, {color[0] * original.a, color[1] * original.a,
                                 color[2] * original.a, original.a})) usedColors[i] = true;
        }
    });
    check(added > 0, "Higher drive adds occupied cells");
    for (bool used : usedColors) check(used, "Default field uses all four glyphs");

    gf::Settings control = settings;
    control.speed = 0;
    control.phase = 1.25f;
    const gf::Frame shifted(control, width, height, 123);
    check(differences(base, shifted) == 0, "Zero speed holds the assigned phase");
    control.scale = 2;
    check(differences(base, gf::Frame(control, width, height, 0)) > 0, "Scale changes field");
    control = settings;
    control.layoutX += pitch / width;
    const gf::Frame relocated(control, width, height, 1.25);
    eachCell([&](float x, float y) {
        const auto original = base.pixel(x, y, 1);
        const auto moved = relocated.pixel(x + pitch, y, 1);
        check(std::abs(original.r - moved.r) < .0001f && std::abs(original.g - moved.g) < .0001f &&
              std::abs(original.b - moved.b) < .0001f && std::abs(original.a - moved.a) < .0001f,
              "Layout translation preserves cell values");
    });

    for (int mode = 2; mode <= 5; ++mode) {
        control = settings;
        control.mode = mode;
        control.strength = 0;
        check(differences(base, gf::Frame(control, width, height, 1.25)) == 0,
              "Zero point strength preserves the free field");
        control.strength = 1;
        const gf::Frame centered(control, width, height, 1.25);
        check(differences(base, centered) > 0, "Each point mode changes the field");
        control.cx = .4f;
        control.cy = .38f;
        check(differences(centered, gf::Frame(control, width, height, 1.25)) > 0,
              "Each point mode responds to an animated point");
    }

    control.loop = true;
    control.period = 4;
    const gf::Frame loop(control, width, height, 1.25);
    check(differences(loop, gf::Frame(control, width, height, 5.25)) == 0, "Loop closes exactly");
    check(differences(loop, gf::Frame(control, width, height, 2.75)) == 0, "Loop reverses smoothly");

    bool widthChangesCoverage = false;
    for (int y = 0; y < height; y += 3) {
        for (int x = 0; x < width; x += 3) {
            const auto full = base.pixel(x + .5f, y + .5f, 1);
            const auto sampled = base.pixel(x + .5f, y + .5f, 2);
            if (full.a != sampled.a) widthChangesCoverage = true;
        }
    }
    check(widthChangesCoverage, "Downsampling widens the antialiasing transition");

    const gf::RGBA clear{0, 0, 0, 0}, black{0, 0, 0, 1}, white{1, 1, 1, 1};
    control = settings;
    control.map = {&clear, solidImage};
    control.influence = 0;
    const gf::Frame inactiveMap(control, width, height, 1.25);
    for (int y = 0; y < height; y += 3) {
        for (int x = 0; x < width; x += 3) {
            check(equal(inactiveMap.pixel(x + .5f, y + .5f, 1), base.pixel(x + .5f, y + .5f, 1)),
                  "Zero map influence preserves procedural pixels");
        }
    }
    control.influence = 1;
    const gf::Frame clearMask(control, width, height, 1.25);
    control.map = {&black, solidImage};
    const gf::Frame opaqueMask(control, width, height, 1.25);
    control.channel = 2;
    const gf::Frame blackMask(control, width, height, 1.25);
    control.map = {&white, solidImage};
    const gf::Frame whiteMask(control, width, height, 1.25);
    control.map = {nullptr, gradientImage};
    const gf::Frame gradient(control, width, height, 1.25);
    int left = 0, right = 0;
    eachCell([&](float x, float y) {
        check(equal(clearMask.pixel(x, y, 1), clear), "Transparent alpha mask empties every cell");
        check(opaqueMask.pixel(x, y, 1).a > 0, "Opaque black alpha mask fills every cell");
        check(equal(blackMask.pixel(x, y, 1), clear), "Black luminance mask empties every cell");
        check(whiteMask.pixel(x, y, 1).a > 0, "White luminance mask fills every cell");
        if (gradient.pixel(x, y, 1).a > 0) {
            if (x < width / 2) ++left;
            else ++right;
        }
    });
    check(left > 0 && right > 3 * left, "Luminance gradient changes density across the grid");

    control.channel = 1;
    control.map = {nullptr, lowerHalf};
    const gf::Frame aligned(control, width, height, 1.25);
    eachCell([&](float x, float y) {
        check((aligned.pixel(x, y, 1).a > 0) == (y >= height / 2),
              "Map sampling follows each cell center in full frame coordinates");
    });

    const gf::RGBA mapColor{.125f, .25f, .375f, .5f};
    control.channel = 3;
    control.map = {&mapColor, solidImage};
    control.colorMix = 1;
    const gf::Frame colored(control, width, height, 1.25);
    eachCell([&](float x, float y) {
        const float alpha = base.pixel(x, y, 1).a;
        check(equal(colored.pixel(x, y, 1), {.25f * alpha, .5f * alpha, .75f * alpha, alpha}),
              "Color-only mode preserves coverage and uses straight map RGB");
    });

    const gf::RGBA tiles[] = {
        {0, 0, .25f, .25f}, {.5f, 0, 0, .5f}, {.75f, .75f, .75f, .75f}, {0, 1, 1, 1}
    };
    control = settings;
    control.atlas = {tiles, quadrantImage};
    const gf::Frame atlas(control, width, height, 1.25);
    control.transparent = false;
    const gf::Frame paperAtlas(control, width, height, 1.25);
    control.transparent = true;
    control.channel = 3;
    control.map = {&mapColor, solidImage};
    control.colorMix = .5f;
    const gf::Frame tintedAtlas(control, width, height, 1.25);
    eachCell([&](float x, float y) {
        const auto original = base.pixel(x, y, 1);
        gf::RGBA expected = clear;
        for (int i = 0; i < 4; ++i) {
            const auto& ink = settings.colors[i];
            if (original.a > 0 &&
                equal(original, {ink[0] * original.a, ink[1] * original.a,
                                 ink[2] * original.a, original.a})) expected = tiles[i];
        }
        check(equal(atlas.pixel(x, y, 1), expected), "Atlas preserves quadrant color and alpha");
        check(equal(paperAtlas.pixel(x, y, 1), {expected.r, expected.g, expected.b, 1}),
              "Black paper preserves premultiplied atlas colors");
        check(equal(tintedAtlas.pixel(x, y, 1),
                    {.5f * (expected.r + .25f * expected.a), .5f * (expected.g + .5f * expected.a),
                     .5f * (expected.b + .75f * expected.a), expected.a}),
              "Color mix tints atlas RGB and preserves atlas alpha");
        const float edgeOffset = .434f * pitch;
        check(equal(atlas.pixel(x + edgeOffset, y + edgeOffset, 1), expected),
              "Glyph lower right does not cross into another quadrant");
    });
    std::cout << "GlyphFlow core checks passed\n";
}
