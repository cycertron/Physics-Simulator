#pragma once
#include <box2d/box2d.h>

class MyContactListener : public b2ContactListener {
public:
    float bounceThreshold = 1.5f; // Velocity threshold below which no bounce occurs

    // Called when two fixtures begin to touch
    void BeginContact(b2Contact* contact) override;

   
};
