#include "DisCoordinates.h"
#include <cmath>

namespace {
constexpr double radians = 3.14159265358979323846 / 180.0;
constexpr double metersPerFoot = 0.3048;
constexpr double a = 6378137.0; // WGS84 semi-major axis in meters
constexpr double f = 1.0 / 298.257223563;
constexpr double e2 = f * (2 - f);

double primeVertical(double lat) {
    const double s = std::sin(lat);
    return a / std::sqrt(1 - e2 * s * s);
}

struct Vector {
    double x, y, z;

    double dot(Vector v) const { return x*v.x + y*v.y + z*v.z; }
};

// Columns are the three unit axes of a local frame in its parent frame.
struct Frame {
    Vector x, y, z;

    Vector toParent(Vector v) const {
        return {x.x*v.x + y.x*v.y + z.x*v.z,
                x.y*v.x + y.y*v.y + z.y*v.z,
                x.z*v.x + y.z*v.y + z.z*v.z};
    }

    Vector toLocal(Vector v) const { return {x.dot(v), y.dot(v), z.dot(v)}; }

    // Extract Z-Y-X angles. At gimbal lock choose zero roll.
    void angles(double& yaw, double& pitch, double& roll) const {
        const double horizontal = std::hypot(x.x, x.y);
        pitch = std::atan2(-x.z, horizontal);
        if (horizontal < 1e-7) {
            yaw = std::atan2(-y.x, y.y);
            roll = 0;
        } else {
            yaw = std::atan2(x.y, x.x);
            roll = std::atan2(y.z, z.z);
        }
    }
};

Frame rotation(double yaw, double pitch, double roll) {
    const double cy = std::cos(yaw), sy = std::sin(yaw);
    const double cp = std::cos(pitch), sp = std::sin(pitch);
    const double cr = std::cos(roll), sr = std::sin(roll);
    return {{cy*cp, sy*cp, -sp},
            {cy*sp*sr - sy*cr, sy*sp*sr + cy*cr, cp*sr},
            {cy*sp*cr + sy*sr, sy*sp*cr - cy*sr, cp*cr}};
}

Frame northEastDown(double lat, double lon) {
    const double s = std::sin(lat), c = std::cos(lat);
    const double sl = std::sin(lon), cl = std::cos(lon);
    return {{-s*cl, -s*sl, c}, {-sl, cl, 0}, {-c*cl, -c*sl, -s}};
}
}

void DisCoordinates::encode(const FlightData& flight, DIS::EntityStatePdu& pdu) {
    const double lat = flight.latitude * radians, lon = flight.longitude * radians;
    // Approximate ellipsoid height with MSFS altitude (no geoid correction).
    const double height = flight.altitude * metersPerFoot;
    const double n = primeVertical(lat);
    const double horizontal = (n + height) * std::cos(lat);
    auto& position = pdu.getEntityLocation();
    position.setX(horizontal * std::cos(lon));
    position.setY(horizontal * std::sin(lon));
    position.setZ((n * (1 - e2) + height) * std::sin(lat));

    // MSFS pitch is positive nose down, bank positive left.
    const Frame ned = northEastDown(lat, lon);
    const Frame body = rotation(flight.heading * radians, -flight.pitch * radians,
                                -flight.bank * radians);
    const Frame ecef{ned.toParent(body.x), ned.toParent(body.y), ned.toParent(body.z)};
    double psi, theta, phi;
    ecef.angles(psi, theta, phi);
    auto& orientation = pdu.getEntityOrientation();
    orientation.setPsi(psi);
    orientation.setTheta(theta);
    orientation.setPhi(phi);

    // MSFS right/up/forward -> DIS forward/right/down -> ECEF.
    const Vector v = ecef.toParent({flight.velZ, flight.velX, -flight.velY});
    auto& velocity = pdu.getEntityLinearVelocity();
    velocity.setX(v.x);
    velocity.setY(v.y);
    velocity.setZ(v.z);
}

FlightData DisCoordinates::decode(const DIS::EntityStatePdu& pdu) {
    FlightData flight{};
    const auto& p = pdu.getEntityLocation();
    const double horizontal = std::hypot(p.getX(), p.getY());
    const double lon = std::atan2(p.getY(), p.getX());
    double lat = std::atan2(p.getZ(), horizontal * (1 - e2));
    for (int i = 0; i < 6; ++i) {
        const double next = std::atan2(p.getZ() + e2 * primeVertical(lat) * std::sin(lat), horizontal);
        if (std::abs(next - lat) < 1e-14) break;
        lat = next;
    }
    // Project onto the ellipsoid normal to avoid dividing by cos(lat) at the poles.
    const double s = std::sin(lat);
    const double height = horizontal * std::cos(lat) + p.getZ() * s - a * std::sqrt(1 - e2*s*s);
    flight.latitude = lat / radians;
    flight.longitude = lon / radians;
    flight.altitude = height / metersPerFoot;

    const auto& angles = pdu.getEntityOrientation();
    const Frame ecef = rotation(angles.getPsi(), angles.getTheta(), angles.getPhi());
    const Frame ned = northEastDown(lat, lon);
    const Frame body{ned.toLocal(ecef.x), ned.toLocal(ecef.y), ned.toLocal(ecef.z)};
    double yaw, pitch, roll;
    body.angles(yaw, pitch, roll);
    flight.heading = std::fmod(yaw / radians + 360, 360);
    flight.pitch = -pitch / radians;
    flight.bank = -roll / radians;

    const auto& velocity = pdu.getEntityLinearVelocity();
    const Vector v = ecef.toLocal({velocity.getX(), velocity.getY(), velocity.getZ()});
    flight.velX = v.y;
    flight.velY = -v.z;
    flight.velZ = v.x;
    // DIS linear velocity cannot supply indicated airspeed.
    return flight;
}
