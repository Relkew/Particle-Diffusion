/// Particle Header

#pragma once
#include <vector>
#include <random>
#include <string>

#ifndef PROJECT_6_DIFFUSION_H
#define PROJECT_6_DIFFUSION_H

struct Vec3
{
    double x, y, z;
};

class Particle
{
private:
    double x ,y, z;

public:
    Particle();
    void step(const Vec3& dir, double step_size);
    double r2() const;

    double getX() const {return x;}
    double getY() const {return y;}
    double getZ() const {return z;}

    void setX(double v) {x=v;}
    void setY(double v) {y=v;}
    void setZ(double v) {z=v;}
};

class Cube
{
private:
    double minB, maxB;

public:
    Cube(double minB, double maxB);
    void reflect(double & x, double & y, double & z) const;
};

class RandomDirectionGenerator
{
private:
    std::mt19937 rng;
    std::uniform_real_distribution<double> uni;

public:
    RandomDirectionGenerator(unsigned seed);
    Vec3 random_direction();
};

class Simulation
{
private:
    std::vector<Particle> particles;
    Cube cube;
    RandomDirectionGenerator randDir;
    double step_size;

public:
    Simulation(int N, double step_size);
    void step_once();
    double compute_msd() const;
    const std::vector<Particle>& get_particles() const { return particles; }

    void run_and_write_csv(int num_steps, const std::string& filename);
    void run_with_positions(int num_steps, const std::string& msd_file, const std::string& pos_file);
};

#endif //PROJECT_6_DIFFUSION_H