#pragma once

#include <string>
#include <vector>

#include "spanwright/line.hpp"
#include "spanwright/sagtension.hpp"

namespace sw {

/// The lowest the conductor comes to the ground in a span.
struct Lowest {
    /// Which span, counted from 0.
    std::size_t span = 0;
    /// The weather case it is in.
    std::string weather;
    /// Where along the line, metres.
    double chainage = 0;
    /// The elevations of the conductor and of the ground, or the crossing's surface, under it.
    double conductor = 0;
    double ground = 0;

    double clearance() const { return conductor - ground; }
};

/// The conductor's elevation along a span hung at a horizontal tension under a load. A wind
/// swings the sag out of the vertical, so the conductor drops below its chord by the sag times
/// the cosine of the swing.
double conductor_elevation(const Line& line, std::size_t span, double horizontal, const Load& load,
                           double x);

/// The lowest point over the ground of every span, in one case at one stage. Between two surveyed
/// points the ground is straight and the conductor is convex, so the clearance has one least
/// value in each stretch, and the search for it is exact. Throws DesignError when the line has
/// no structures or no ground profile.
std::vector<Lowest> lowest(const Line& line, const Case& c, Stage stage);

/// Each span's lowest point over the ground in whichever case brings the conductor lowest,
/// final.
std::vector<Lowest> clearances(const Line& line, const SagTension& st);

/// The lowest the conductor comes to a crossing's surface in one case at one stage, over the
/// stretch of the line it crosses. Throws DesignError when the crossing is not under the line.
Lowest over_crossing(const Line& line, const Crossing& crossing, const Case& c, Stage stage);

/// A crossing and the lowest the final conductor comes to it in any case.
struct CrossingCheck {
    Crossing crossing;
    Lowest lowest;

    bool enough() const { return lowest.clearance() >= crossing.clearance; }
};

/// Every crossing of the line, checked.
std::vector<CrossingCheck> crossings(const Line& line, const SagTension& st);

/// How near the conductor comes to an object beside the line in one case.
struct Nearness {
    std::string weather;
    /// How far the wind blows the conductor out toward the object, and its elevation there.
    double blown = 0;
    double elevation = 0;
    /// The straight distance from the conductor to the object's top corner.
    double distance = 0;
};

/// How near the final conductor comes to an object in a case: swung out by the wind toward it,
/// its sag below the chord turned through the swing, so it moves out by the sag times the sine
/// of the swing and down by the sag times its cosine. Throws DesignError when the object is not
/// beside a span of the line.
Nearness near_object(const Line& line, const Object& object, const Case& c);

/// An object beside the line and the nearest the conductor comes to it in any case.
struct ObjectCheck {
    Object object;
    Nearness nearest;

    bool enough() const { return nearest.distance >= object.clearance; }
};

/// Every object of the line, checked.
std::vector<ObjectCheck> objects(const Line& line, const SagTension& st);

}  // namespace sw
