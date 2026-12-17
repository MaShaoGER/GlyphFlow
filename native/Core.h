#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace gf {

struct RGBA { float r, g, b, a; };

struct Image {
    const void* context = nullptr;
    // Coordinates use the top-left origin. The callback returns premultiplied RGBA.
    RGBA (*sample)(const void*, float u, float v) = nullptr;
};

struct Settings {
    int cols = 40, rows = 60, seed = 3, mode = 1;
    float speed = 1, density = .51f, gap = .13f, drive = 0;
    float scale = 1, phase = 0, cx = .5f, cy = .5f, strength = 1;
    float layoutX = .5f, layoutY = .425f, areaW = .912f, areaH = .795f;
    float period = 5;
    bool loop = false;
    bool transparent = false;
    float colors[4][3] = {
        {18.f / 255, 98.f / 255, 1},
        {1, 65.f / 255, 44.f / 255},
        {241.f / 255, 246.f / 255, 1},
        {72.f / 255, 236.f / 255, 1},
    };
    Image map, atlas;
    int channel = 1;
    float influence = 1, colorMix = 0;
    bool bands = false, invert = false;
    float threshold = .2f;
};

namespace detail {

inline float fract(float x) { return x - std::floor(x); }
inline float mod(float x, float period) { return x - period * std::floor(x / period); }
inline float mix(float a, float b, float t) { return a * (1 - t) + b * t; }
inline float smooth(float t) { return t * t * (3 - 2 * t); }

inline float lattice(float x, float y) {
    float hx = fract(x * .1031f);
    float hy = fract(y * .1030f);
    float hz = fract(x * .0973f);
    const float offset = hx * (hy + 33.33f) + hy * (hz + 33.33f) + hz * (hx + 33.33f);
    hx += offset;
    hy += offset;
    hz += offset;
    return fract((hx + hy) * hz);
}

inline float field(float x, float y) {
    const float ix = std::floor(x), iy = std::floor(y);
    const float sx = smooth(x - ix), sy = smooth(y - iy);
    return mix(mix(lattice(ix, iy), lattice(ix + 1, iy), sx),
               mix(lattice(ix, iy + 1), lattice(ix + 1, iy + 1), sx), sy);
}

} // namespace detail

class Frame {
public:
    Frame(const Settings& settings, int fullWidth, int fullHeight, double seconds)
        : cols_(std::max(1, settings.cols)), rows_(std::max(1, settings.rows)),
          pitch_(std::min(std::max(.001f, settings.areaW) * std::max(1, fullWidth) / cols_,
                          std::max(.001f, settings.areaH) * std::max(1, fullHeight) / rows_)),
          centerX_(settings.layoutX * fullWidth), centerY_(settings.layoutY * fullHeight),
          size_(1 - std::clamp(settings.gap, 0.f, .999f)),
          paperAlpha_(settings.transparent ? 0.f : 1.f),
          atlas_(settings.atlas),
          cells_(static_cast<std::size_t>(cols_) * rows_, Empty) {
        using namespace detail;
        for (int i = 0; i < 4; ++i) {
            std::copy_n(settings.colors[i], 3, colors_[i]);
        }
        if (settings.loop) {
            const double period = std::max(.001f, settings.period);
            // A smooth back-and-forth clock closes the loop with zero velocity at each turn.
            seconds = .25 * period * (1 - std::cos(6.283185307179586 * std::remainder(seconds, period) / period));
        }
        const float s = static_cast<float>(seconds * settings.speed + settings.phase);
        const float seedX = mod(settings.seed * 3.71f, 91);
        const float seedY = mod(settings.seed * 9.37f, 91);
        const float sampleScale = 1 / std::max(.01f, settings.scale);
        const float pointX = settings.cx * fullWidth;
        const float pointY = settings.cy * fullHeight;
        const float pointScale = 1.f / std::max(1, std::min(fullWidth, fullHeight));
        const float mapInfluence = !settings.bands && settings.channel == 3 ? 0.f
                                  : std::clamp(settings.influence, 0.f, 1.f);
        const bool useBands = settings.bands && settings.map.sample && mapInfluence > 0;
        const float threshold = std::clamp(settings.threshold, 0.f, 1.f);
        const float colorMix = std::clamp(settings.colorMix, 0.f, 1.f);
        const bool useMap = settings.map.sample && (mapInfluence > 0 || colorMix > 0);
        if (useMap && colorMix > 0) tints_.resize(cells_.size());

        for (int y = 0; y < rows_; ++y) {
            for (int x = 0; x < cols_; ++x) {
                const std::size_t index = static_cast<std::size_t>(y) * cols_ + x;
                RGBA mapPixel{};
                if (useMap) {
                    const float cellX = centerX_ + (x + .5f - .5f * cols_) * pitch_;
                    const float cellY = centerY_ + (y + .5f - .5f * rows_) * pitch_;
                    const float u = std::clamp(cellX / std::max(1, fullWidth), 0.f, 1.f);
                    const float v = std::clamp(cellY / std::max(1, fullHeight), 0.f, 1.f);
                    mapPixel = settings.map.sample(settings.map.context, u, v);
                }
                float brightness = 0;
                if (useBands) {
                    brightness = std::clamp(static_cast<float>(.2126 * mapPixel.r +
                                             .7152 * mapPixel.g + .0722 * mapPixel.b), 0.f, 1.f);
                    if (mapInfluence == 1) {
                        setCell(index, brightnessGlyph(brightness, threshold, settings.invert),
                                mapPixel, colorMix);
                        continue;
                    }
                    if (settings.invert) brightness = 1 - brightness;
                }

                float px = ((x + .5f) / cols_ - .5f) * 4.1f * sampleScale + seedX;
                float py = ((y + .5f) / rows_ - .5f) * 6.15f * sampleScale + seedY;
                float bias = 0;
                if (settings.mode >= 2 && settings.mode <= 5 && settings.strength != 0) {
                    // Work in aspect-corrected image coordinates. The lattice itself stays fixed.
                    const float dx = (centerX_ + (x + .5f - .5f * cols_) * pitch_ - pointX)
                                     * pointScale;
                    const float dy = (centerY_ + (y + .5f - .5f * rows_) * pitch_ - pointY)
                                     * pointScale;
                    const float radiusSquared = dx * dx + dy * dy;
                    const float strength = settings.strength;
                    if (settings.mode == 2) {
                        const float influence = strength / (1 + 12 * radiusSquared);
                        px -= 3.0f * dx * influence;
                        py -= 3.0f * dy * influence;
                        bias = .13f * influence * (1 - std::min(1.f, 4 * radiusSquared));
                    } else if (settings.mode == 3) {
                        const float radius = std::sqrt(radiusSquared);
                        const float wave = std::cos(6.2831853f * (2.2f * radius - .56f * s));
                        const float influence = strength / (1 + 4 * radiusSquared);
                        px += 2.3f * dx * influence * (1 + .5f * wave);
                        py += 2.3f * dy * influence * (1 + .5f * wave);
                        bias = .11f * wave * influence;
                    } else if (settings.mode == 4) {
                        const float influence = strength / (1 + 10 * radiusSquared);
                        const float angle = influence * (2.0f + .6f * std::sin(.8f * s));
                        const float c = std::cos(angle), k = std::sin(angle);
                        px += 6 * (dx * (c - 1) - dy * k);
                        py += 6 * (dx * k + dy * (c - 1));
                        bias = .055f * influence;
                    } else {
                        const float along = .8944f * dx + .4472f * dy;
                        const float across = -.4472f * dx + .8944f * dy;
                        const float distance = mod(along - .44f * s + 1, 2) - 1;
                        const float band = strength * std::exp(-42 * distance * distance)
                                           / (1 + 5 * across * across);
                        px -= .76f * band;
                        py -= .38f * band;
                        bias = .18f * band;
                    }
                }

                const float wx = field(px * .77f - .31f * s, py * .77f + .22f * s);
                const float wy = field(px * .74f + .34f * s + 21, py * .74f + .17f * s + 21);
                const float qx = px + .28f * s + 1.53f * (wx - .5f);
                const float qy = py - .74f * s + 1.53f * (wy - .5f);
                const float grain = field(qx * 3.3f + 7.1f, qy * 3.3f + 7.1f);
                const float mass = .71f * field(qx, qy)
                                 + .21f * field(qx * 2.04f + 13.2f, qy * 2.04f + 13.2f)
                                 + .08f * grain;
                float edge = mass + settings.density - 1
                           + settings.drive * (.08f + .14f * wx) + bias;
                if (useMap && !useBands && mapInfluence > 0) {
                    const float signal = settings.channel == 2
                        ? .2126f * mapPixel.r + .7152f * mapPixel.g + .0722f * mapPixel.b
                        : mapPixel.a;
                    edge = mix(edge, mass + std::clamp(signal, 0.f, 1.f) - 1, mapInfluence);
                }
                Glyph glyph = Empty;
                float family = 0;
                if (!(edge < 0)) {
                    family = field(qx * 1.48f + 31, qy * 1.48f + .27f * s)
                           + .28f * (grain - .5f);
                    if (edge < .043f || family < .21f) glyph = Cyan;
                    else if (family < .385f) glyph = White;
                    else if (family < .59f) glyph = Red;
                    else glyph = Blue;
                }
                if (useBands) {
                    const float internal = proceduralBrightness(glyph, edge, family, threshold);
                    glyph = brightnessGlyph(mix(internal, brightness, mapInfluence), threshold);
                }
                setCell(index, glyph, mapPixel, colorMix);
            }
        }
    }

    RGBA pixel(float fullX, float fullY, float pixelWidth) const {
        const float gridX = (fullX - centerX_) / pitch_ + .5f * cols_;
        const float gridY = (fullY - centerY_) / pitch_ + .5f * rows_;
        if (!(gridX >= 0 && gridX < cols_ && gridY >= 0 && gridY < rows_)) {
            return {0, 0, 0, paperAlpha_};
        }

        const int x = static_cast<int>(gridX), y = static_cast<int>(gridY);
        const std::size_t index = static_cast<std::size_t>(y) * cols_ + x;
        const Glyph glyph = cells_[index];
        if (glyph == Empty) return {0, 0, 0, paperAlpha_};

        const float vx = (gridX - x - .5f) / size_;
        const float vy = (gridY - y - .5f) / size_;
        const float ax = std::abs(vx), ay = std::abs(vy);
        const float box = std::max(ax, ay) - .5f;
        const RGBA tint = tints_.empty() ? RGBA{} : tints_[index];
        if (atlas_.sample) {
            if (box > 0) return {0, 0, 0, paperAlpha_};
            const float u = atlasCoordinate(vx, glyph == Red || glyph == Cyan);
            const float v = atlasCoordinate(vy, glyph == White || glyph == Cyan);
            RGBA ink = atlas_.sample(atlas_.context, u, v);
            if (tint.a > 0) {
                ink.r = detail::mix(ink.r, tint.r * ink.a, tint.a);
                ink.g = detail::mix(ink.g, tint.g * ink.a, tint.a);
                ink.b = detail::mix(ink.b, tint.b * ink.a, tint.a);
            }
            if (paperAlpha_) ink.a = 1.f;
            return ink;
        }

        float distance;
        switch (glyph) {
            case Cyan:
                distance = std::max(std::max(ax, ay) - .268f, std::abs(ax - ay) * .7071f - .061f);
                break;
            case White:
                distance = box;
                break;
            case Red: {
                const float stripe = std::abs(vx - std::floor(vx * 3 + .5f) / 3) - .116f;
                distance = std::max(box, stripe);
                break;
            }
            default: {
                const float radius = std::sqrt(vx * vx + vy * vy);
                distance = std::min(std::abs(radius - .392f) - .097f, radius - .163f);
                break;
            }
        }

        const float extent = .58f * (std::max(pixelWidth, .00001f) / (pitch_ * size_));
        const float coverage = 1 - detail::smooth(std::clamp((distance + extent) / (2 * extent), 0.f, 1.f));
        const float* color = colors_[glyph];
        if (tint.a > 0) {
            return {detail::mix(color[0], tint.r, tint.a) * coverage,
                    detail::mix(color[1], tint.g, tint.a) * coverage,
                    detail::mix(color[2], tint.b, tint.a) * coverage,
                    paperAlpha_ ? 1.f : coverage};
        }
        return {color[0] * coverage, color[1] * coverage, color[2] * coverage,
                paperAlpha_ ? 1.f : coverage};
    }

private:
    enum Glyph : unsigned char { Blue, Red, White, Cyan, Empty };

    static Glyph brightnessGlyph(float brightness, float threshold, bool invert = false) {
        const auto reaches = [=](double fraction) {
            const double boundary = threshold + fraction * (1.0 - threshold);
            return invert ? brightness <= static_cast<float>(1 - boundary)
                          : brightness >= static_cast<float>(boundary);
        };
        if (!reaches(0)) return Empty;
        if (reaches(.75)) return White;
        if (reaches(.5)) return Red;
        if (reaches(.25)) return Blue;
        return Cyan;
    }

    static float proceduralBrightness(Glyph glyph, float edge, float family, float threshold) {
        if (glyph == Empty) {
            return threshold - std::max(threshold, .01f) * std::clamp(-edge, .01f, 1.f);
        }
        // The existing field chooses glyphs in a different order. Place its score inside
        // the matching band so blending starts from the procedural glyph in each cell.
        float band;
        float position;
        switch (glyph) {
            case Cyan: band = 0; position = edge / .043f; break;
            case Blue: band = 1; position = (family - .59f) / .55f; break;
            case Red: band = 2; position = (family - .385f) / .205f; break;
            default: band = 3; position = (family - .21f) / .175f; break;
        }
        return threshold + .25f * (1 - threshold) * (band + std::clamp(position, .01f, .99f));
    }

    void setCell(std::size_t index, Glyph glyph, RGBA mapPixel, float colorMix) {
        if (glyph == Empty) return;
        cells_[index] = glyph;
        if (!tints_.empty() && mapPixel.a > 0) {
            tints_[index] = {mapPixel.r / mapPixel.a, mapPixel.g / mapPixel.a,
                             mapPixel.b / mapPixel.a, colorMix};
        }
    }

    static float atlasCoordinate(float coordinate, bool secondHalf) {
        const float start = secondHalf ? .5f : 0.f;
        const float end = start + .5f;
        // Each tile owns a half-open interval so its outer edge cannot select the next tile.
        return std::clamp(start + .5f * (coordinate + .5f), start, std::nextafter(end, start));
    }

    int cols_, rows_;
    float pitch_, centerX_, centerY_, size_, paperAlpha_;
    Image atlas_;
    float colors_[4][3]{};
    std::vector<Glyph> cells_;
    std::vector<RGBA> tints_;
};

} // namespace gf
