#include "collisionlisterner.hpp"

void MyContactListener::BeginContact(b2Contact* contact) {
    b2Body* bodyA = contact->GetFixtureA()->GetBody();
    b2Body* bodyB = contact->GetFixtureB()->GetBody();

    b2Vec2 vA = bodyA->GetLinearVelocity();
    b2Vec2 vB = bodyB->GetLinearVelocity();

    b2Vec2 relVel = vA - vB;
    float speed = relVel.Length();

    if (speed < bounceThreshold) {
        // Disable bounce for slow contacts
        contact->SetRestitution(0.0f);
    }
  
}

