#pragma once

#include <random>

inline double random_double()
{
  // One generator per thread: rand() takes a global lock, so threads queue.
  thread_local std::mt19937 rng{std::random_device{}()};
  return std::uniform_real_distribution<double>{0.0, 1.0}(rng);
}

inline double random_double(double min, double max)
{
  // Returns a random real in [min,max).
  return min + (max - min) * random_double();
}
