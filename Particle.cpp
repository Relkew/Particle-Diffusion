/// Particle Class

#include "Particle.h"
#include "CSVWriter.h"
#include <cmath>

/// Particle
Particle::Particle() : x(0.0), y(0.0), z(0.0) {}

void Particle::step(const Vec3& dir, double step_size)
{
    x += step_size * dir.x;
    y += step_size * dir.y;
    z += step_size * dir.z;
}

double Particle::r2() const
{
    return x * x + y * y + z * z;
}

/// Cube
Cube::Cube(double minB, double maxB) : minB(minB), maxB(maxB) {}

void Cube::reflect(double& x, double& y, double& z) const
{
    auto reflect_one = [&](double& v)
    {
        if (v > maxB) v = maxB - (v - maxB);
        if (v < minB) v = minB + (minB - v);
    };
    reflect_one(x);
    reflect_one(y);
    reflect_one(z);
}

/// Random Direction
RandomDirectionGenerator::RandomDirectionGenerator(unsigned seed)
    : rng(seed), uni(0.0, 1.0) {}

Vec3 RandomDirectionGenerator::random_direction() {
    double u = uni(rng);
    double v = uni(rng);

    double cos_theta = 2.0 * u - 1.0;
    double phi = 2.0 * M_PI * v;
    double sin_theta = std::sqrt(1.0 - cos_theta*cos_theta);

    return {
        sin_theta * std::cos(phi),
        sin_theta * std::sin(phi),
        cos_theta
    };
}

/// Simulation
Simulation::Simulation(int N, double step_size)
    : cube(-0.5, 0.5), randDir(12345), step_size(step_size)
{
    particles.resize(N);
}

void Simulation::step_once() {
    for (auto& p : particles) {
        Vec3 dir = randDir.random_direction();
        p.step(dir, step_size);

        double x = p.getX();
        double y = p.getY();
        double z = p.getZ();

        cube.reflect(x, y, z);

        p.setX(x);
        p.setY(y);
        p.setZ(z);
    }
}

double Simulation::compute_msd() const {
    double sum = 0.0;
    for (const auto& p : particles) {
        sum += p.r2();
    }
    return sum / particles.size();
}

void Simulation::run_and_write_csv(int num_steps, const std::string& filename) {
    CSVWriter writer(filename);

    for (int step = 0; step < num_steps; ++step) {
        step_once();
        double msd = compute_msd();
        writer.write_row(step, msd);
    }
}

void Simulation::run_with_positions(int num_steps, const std::string& msd_file, const std::string& pos_file)
{
    CSVWriter msd_writer(msd_file);
    CSVWriter pos_writer(pos_file);

    for (int step = 0; step < num_steps; ++step) {

        step_once();

        // Write MSD
        double msd = compute_msd();
        msd_writer.write_row(step, msd);

        // Write particle positions
        for (int i = 0; i < particles.size(); ++i) {
            pos_writer.write_particle(step, i,
                                      particles[i].getX(),
                                      particles[i].getY(),
                                      particles[i].getZ());
        }
    }
}