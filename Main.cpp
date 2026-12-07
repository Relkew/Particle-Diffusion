#include <SFML/Graphics.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cmath>
#include <filesystem>
#include <format>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

#include "Particle.h"

namespace
{
    constexpr unsigned WIN_W = 1200;
    constexpr unsigned WIN_H = 700;

    constexpr int    N_PARTICLES = 2500;
    constexpr double STEP_SIZE   = 0.025;

    // 3D view (left side of the window)
    const sf::Vector2f CENTER_3D{350.f, 370.f};
    constexpr float CAM_DIST = 3.2f;
    constexpr float FOCAL    = 1100.f;
    constexpr float TILT     = 0.45f;   // fixed camera tilt (radians)

    // MSD plot rectangle (right side of the window)
    constexpr float PLOT_L = 790.f, PLOT_R = 1150.f;
    constexpr float PLOT_T = 150.f, PLOT_B = 560.f;
    constexpr double PLOT_Y_MAX = 0.30;

    struct Projected
    {
        sf::Vector2f pos;
        float scale;
    };

    // Rotate about the vertical axis (yaw), tilt about x, then perspective-project.
    Projected project(double x, double y, double z, float yaw)
    {
        const float cy = std::cos(yaw), sy = std::sin(yaw);
        const float ct = std::cos(TILT), st = std::sin(TILT);

        const float fx = static_cast<float>(x);
        const float fy = static_cast<float>(y);
        const float fz = static_cast<float>(z);

        const float x1 =  fx * cy + fz * sy;
        const float z1 = -fx * sy + fz * cy;
        const float y2 =  fy * ct - z1 * st;
        const float z2 =  fy * st + z1 * ct;

        const float s = FOCAL / (CAM_DIST - z2);   // closer to camera => bigger
        return {{CENTER_3D.x + x1 * s, CENTER_3D.y - y2 * s}, s};
    }

    void add_quad(std::vector<sf::Vertex>& v, sf::Vector2f c, float h, sf::Color col)
    {
        const sf::Vector2f a{c.x - h, c.y - h}, b{c.x + h, c.y - h};
        const sf::Vector2f d{c.x + h, c.y + h}, e{c.x - h, c.y + h};
        v.push_back(sf::Vertex{a, col});
        v.push_back(sf::Vertex{b, col});
        v.push_back(sf::Vertex{d, col});
        v.push_back(sf::Vertex{a, col});
        v.push_back(sf::Vertex{d, col});
        v.push_back(sf::Vertex{e, col});
    }

    sf::Color lerp_colour(sf::Color a, sf::Color b, float t)
    {
        t = std::clamp(t, 0.f, 1.f);
        return sf::Color(
            static_cast<std::uint8_t>(a.r + (b.r - a.r) * t),
            static_cast<std::uint8_t>(a.g + (b.g - a.g) * t),
            static_cast<std::uint8_t>(a.b + (b.b - a.b) * t));
    }

    sf::Vector2f plot_point(double step, double msd, double x_max)
    {
        const float x = PLOT_L + static_cast<float>(step / x_max) * (PLOT_R - PLOT_L);
        const float y = PLOT_B - static_cast<float>(msd / PLOT_Y_MAX) * (PLOT_B - PLOT_T);
        return {x, y};
    }
}

int main()
{
    Simulation sim(N_PARTICLES, STEP_SIZE);
    std::vector<double> msd_hist;
    int step_count = 0;

    sf::RenderWindow window(sf::VideoMode({WIN_W, WIN_H}), "Diffusion in a reflecting cube");
    window.setFramerateLimit(60);

    // Font for labels (macOS system fonts)
    sf::Font font;
    const char* font_paths[] = {
        "/System/Library/Fonts/Supplemental/Arial.ttf",
        "/System/Library/Fonts/Helvetica.ttc"
    };
    bool have_font = false;
    for (const char* path : font_paths)
    {
        if (font.openFromFile(path)) { have_font = true; break; }
    }
    if (!have_font)
        std::cerr << "Could not load a font; labels will be hidden.\n";

    auto draw_text = [&](const std::string& str, unsigned size, sf::Vector2f pos, sf::Color col)
    {
        if (!have_font) return;
        sf::Text t(font, str, size);
        t.setFillColor(col);
        t.setPosition(pos);
        window.draw(t);
    };

    int   steps_per_frame = 2;
    bool  paused = false;
    float yaw = 0.f;

    // GIF recording: press G to toggle, frames are saved to ./frames
    bool recording = false;
    int  frame_count = 0;
    std::filesystem::create_directories("frames");

    std::cout << "Controls: Space = pause, Up/Down = speed, R = reset, G = record frames, Esc = quit\n";

    while (window.isOpen())
    {
        while (const std::optional event = window.pollEvent())
        {
            if (event->is<sf::Event::Closed>())
            {
                window.close();
            }
            else if (const auto* key = event->getIf<sf::Event::KeyPressed>())
            {
                switch (key->code)
                {
                    case sf::Keyboard::Key::Escape: window.close(); break;
                    case sf::Keyboard::Key::Space:  paused = !paused; break;
                    case sf::Keyboard::Key::Up:     steps_per_frame = std::min(steps_per_frame * 2, 64); break;
                    case sf::Keyboard::Key::Down:   steps_per_frame = std::max(steps_per_frame / 2, 1); break;
                    case sf::Keyboard::Key::G:
                        recording = !recording;
                        std::cout << (recording ? "Recording...\n" : "Stopped.\n");
                        break;
                    case sf::Keyboard::Key::R:
                        sim = Simulation(N_PARTICLES, STEP_SIZE);
                        msd_hist.clear();
                        step_count = 0;
                        break;
                    default: break;
                }
            }
        }

        if (!paused)
        {
            for (int s = 0; s < steps_per_frame; s++)
            {
                sim.step_once();
                msd_hist.push_back(sim.compute_msd());
                step_count++;
            }
        }
        yaw += 0.006f;   // slow automatic rotation (keeps going while paused)

        window.clear(sf::Color(8, 8, 18));

        // ---- 3D cube wireframe ----
        std::vector<sf::Vertex> edges;
        for (int i = 0; i < 8; i++)
        {
            for (int b = 0; b < 3; b++)
            {
                const int j = i ^ (1 << b);
                if (j < i) continue;
                auto corner = [](int k) {
                    return std::array<double, 3>{(k & 1) ? 0.5 : -0.5, (k & 2) ? 0.5 : -0.5, (k & 4) ? 0.5 : -0.5};
                };
                const auto ca = corner(i), cb = corner(j);
                const sf::Color edge_col(110, 110, 135);
                edges.push_back(sf::Vertex{project(ca[0], ca[1], ca[2], yaw).pos, edge_col});
                edges.push_back(sf::Vertex{project(cb[0], cb[1], cb[2], yaw).pos, edge_col});
            }
        }
        window.draw(edges.data(), edges.size(), sf::PrimitiveType::Lines);

        // ---- particles (colour = distance from the origin) ----
        std::vector<sf::Vertex> quads;
        quads.reserve(sim.get_particles().size() * 6);
        for (const auto& p : sim.get_particles())
        {
            const Projected pr = project(p.getX(), p.getY(), p.getZ(), yaw);
            const float r = static_cast<float>(std::sqrt(p.r2()));
            const sf::Color col = lerp_colour(sf::Color(80, 170, 255), sf::Color(255, 140, 60), r / 0.8f);
            add_quad(quads, pr.pos, 0.006f * pr.scale, col);
        }
        window.draw(quads.data(), quads.size(), sf::PrimitiveType::Triangles);

        // ---- MSD plot ----
        const double x_max = std::max(1000, step_count);

        // axes
        std::vector<sf::Vertex> axes = {
            sf::Vertex{{PLOT_L, PLOT_T}, sf::Color(150, 150, 165)},
            sf::Vertex{{PLOT_L, PLOT_B}, sf::Color(150, 150, 165)},
            sf::Vertex{{PLOT_L, PLOT_B}, sf::Color(150, 150, 165)},
            sf::Vertex{{PLOT_R, PLOT_B}, sf::Color(150, 150, 165)}
        };
        window.draw(axes.data(), axes.size(), sf::PrimitiveType::Lines);

        // y ticks
        for (int k = 0; k <= 3; k++)
        {
            const double v = 0.1 * k;
            const sf::Vector2f p = plot_point(0, v, x_max);
            std::vector<sf::Vertex> tick = {
                sf::Vertex{{p.x - 5.f, p.y}, sf::Color(150, 150, 165)},
                sf::Vertex{{p.x, p.y}, sf::Color(150, 150, 165)}
            };
            window.draw(tick.data(), tick.size(), sf::PrimitiveType::Lines);
            draw_text(std::format("{:.1f}", v), 14, {p.x - 38.f, p.y - 9.f}, sf::Color(170, 170, 185));
        }
        draw_text("0", 14, {PLOT_L - 4.f, PLOT_B + 6.f}, sf::Color(170, 170, 185));
        draw_text(std::format("{}", static_cast<int>(x_max)), 14, {PLOT_R - 24.f, PLOT_B + 6.f}, sf::Color(170, 170, 185));

        // reference: equilibrium value for uniform points in the cube, <r^2> = 3 * (1/12) = 0.25
        {
            const sf::Vector2f a = plot_point(0, 0.25, x_max), b = plot_point(x_max, 0.25, x_max);
            std::vector<sf::Vertex> ref = {sf::Vertex{a, sf::Color(90, 160, 90)}, sf::Vertex{b, sf::Color(90, 160, 90)}};
            window.draw(ref.data(), ref.size(), sf::PrimitiveType::Lines);
            draw_text("uniform limit 0.25", 14, {PLOT_L + 8.f, a.y - 20.f}, sf::Color(110, 190, 110));
        }

        // reference: free diffusion (no walls), <r^2> = n * step^2
        {
            const double n_end = std::min(x_max, PLOT_Y_MAX / (STEP_SIZE * STEP_SIZE));
            std::vector<sf::Vertex> free_line = {
                sf::Vertex{plot_point(0, 0, x_max), sf::Color(150, 110, 110)},
                sf::Vertex{plot_point(n_end, n_end * STEP_SIZE * STEP_SIZE, x_max), sf::Color(150, 110, 110)}
            };
            window.draw(free_line.data(), free_line.size(), sf::PrimitiveType::Lines);
        }

        // measured MSD
        if (msd_hist.size() > 1)
        {
            std::vector<sf::Vertex> curve;
            curve.reserve(msd_hist.size());
            for (std::size_t i = 0; i < msd_hist.size(); i++)
                curve.push_back(sf::Vertex{plot_point(static_cast<double>(i), msd_hist[i], x_max), sf::Color(255, 200, 80)});
            window.draw(curve.data(), curve.size(), sf::PrimitiveType::LineStrip);
        }

        // ---- text ----
        draw_text("Diffusion in a reflecting cube", 26, {20.f, 16.f}, sf::Color(230, 230, 240));
        draw_text(std::format("N = {} particles, step size = {}", N_PARTICLES, STEP_SIZE), 16, {20.f, 52.f}, sf::Color(160, 160, 175));
        draw_text(std::format("step {}", step_count), 20, {20.f, WIN_H - 40.f}, sf::Color(200, 200, 215));

        draw_text("Mean squared displacement", 20, {PLOT_L, PLOT_T - 40.f}, sf::Color(230, 230, 240));
        draw_text("<r^2>", 14, {PLOT_L - 30.f, PLOT_T - 22.f}, sf::Color(170, 170, 185));
        draw_text("step", 14, {PLOT_R - 28.f, PLOT_B + 26.f}, sf::Color(170, 170, 185));
        draw_text("measured", 14, {PLOT_L + 8.f, PLOT_B + 50.f}, sf::Color(255, 200, 80));
        draw_text("free diffusion (n x step^2)", 14, {PLOT_L + 100.f, PLOT_B + 50.f}, sf::Color(170, 125, 125));

        window.display();

        if (recording)
        {
            sf::Texture capture(window.getSize());
            capture.update(window);
            capture.copyToImage().saveToFile(std::format("frames/frame_{:04d}.png", frame_count++));
        }
    }

    return 0;
}