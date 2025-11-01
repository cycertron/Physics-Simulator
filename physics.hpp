#pragma once

#include <box2d/box2d.h>
#include <vector>
#include "shapes.hpp"
#include "collisionlisterner.hpp"

#define SCALE 30.f // Convert between SFML pixels and Box2D meters

class PhysicsEngine {
public:
    PhysicsEngine();                              // Constructor: Initializes the Box2D world
    ~PhysicsEngine();                             // Destructor

    void setGravity(float gravityY);              // Dynamically change vertical gravity
    void step(float timeStep, std::vector<Shape>& shapes);  // Add shapes parameter // Advance the physics world by one step
    void syncShapes(std::vector<Shape>& shapes);  // Sync Box2D body positions to SFML shapes
    void createPhysicsBody(Shape& shape); // Create Box2D body
    void updateBodyType(Shape& shape);
    void deletebody(Shape& shape); // Delete Box2D body associated with a shape

    // Enhanced Rope/Joint functionality
    void createRope(Rope& rope, std::vector<Shape>& shapes);
    void deleteRope(Rope& rope);
    void updateRopeParameters(Rope& rope, std::vector<Shape>& shapes);
    void enableRope(Rope& rope, bool enable, std::vector<Shape>& shapes);

   

    // Utility functions
    float calculateDistance(const Shape& shapeA, const Shape& shapeB) const;

    // Save State functionality with full joint type support
    void saveCurrentState(std::vector<Shape>& shapes, std::vector<Rope>& ropes);
    void restoreToSavedState(std::vector<Shape>& shapes, std::vector<Rope>& ropes);
    bool hasSavedState() const { return savedStateExists; }

    //pause and play 
    bool ispaused = false;                        // Flag to pause the simulation

private:
    b2World world;                                // Box2D physics world
    MyContactListener contactListener;

    //Helper functions for rigid joints
    float calculateMinimumDistance(const Shape & shapeA, const Shape & shapeB) const;
    void createRigidJoint(Rope & rope, std::vector<Shape>&shapes);

    // Joint parameter validation 
    bool validateJointParameters(const Rope& rope) const;

    //Save state storage
    bool savedStateExists = false;
    std::vector<Shape> savedShapes;
    std::vector<Rope> savedRopes;
};

