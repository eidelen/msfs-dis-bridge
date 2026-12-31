#pragma once

// Geodetic degrees, altitude in feet, true heading in degrees.
// MSFS pitch and bank in degrees (positive nose down and left).
// Body velocities in m/s: X right, Y up, Z forward.
struct FlightData {
    double latitude;
    double longitude;
    double altitude;
    double pitch;
    double bank;
    double yaw;
    double heading;
    double airspeed; // indicated knots, unavailable on DIS decode
    double velX;
    double velY;
    double velZ;
};
