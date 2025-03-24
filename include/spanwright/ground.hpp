#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace sw {

/// A surveyed point of the ground along the line.
struct GroundPoint {
    double chainage = 0;
    double elevation = 0;
    /// The line of the file it came from, for messages.
    int line = 0;
};

/// The ground under the line, surveyed at points along it and taken as straight between them.
class Ground {
  public:
    Ground() = default;

    /// Throws InputError when there are fewer than two points or they do not run forward.
    explicit Ground(std::vector<GroundPoint> points);

    const std::vector<GroundPoint>& points() const { return points_; }
    bool empty() const { return points_.empty(); }

    /// Where the survey starts and ends.
    double first() const;
    double last() const;

    /// The elevation at a chainage, between the points either side. Throws DesignError when the
    /// chainage is outside the survey.
    double at(double chainage) const;

    /// The surveyed points from one chainage to another, ends excluded.
    std::vector<GroundPoint> between(double from, double to) const;

  private:
    std::vector<GroundPoint> points_;
};

/// Reads a ground profile from CSV: a heading, then one row per point. The heading names a
/// chainage or station column and an elevation column, each with its unit if it is not metres,
/// as "station (ft),elevation (ft)". Lines starting with # are comments.
Ground parse_ground(std::string_view text);

/// Reads a ground profile from a file, an InputError naming the file when it cannot be read.
Ground read_ground(const std::string& path);

}  // namespace sw
