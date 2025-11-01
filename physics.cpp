#include "physics.hpp"
#include <iostream>
#include <algorithm> // For std::min

PhysicsEngine::PhysicsEngine()
    : world(b2Vec2(0.f, 9.8f))
{
    world.SetContactListener(&contactListener);
}

PhysicsEngine::~PhysicsEngine() {
    // Clean up all physics bodies
    for (b2Body* body = world.GetBodyList(); body; ) {
        b2Body* next = body->GetNext();
        world.DestroyBody(body);
        body = next;
    }

    // Clean up all joints
    for (b2Joint* joint = world.GetJointList(); joint; ) {
        b2Joint* next = joint->GetNext();
        world.DestroyJoint(joint);
        joint = next;
    }
}


void PhysicsEngine::setGravity(float gravityY) {
    world.SetGravity(b2Vec2(0.f, gravityY));
}

void PhysicsEngine::step(float timeStep, std::vector<Shape>& shapes) {
    const int32 velocityIterations = 8;
    const int32 positionIterations = 3;

    if (!ispaused) {
        for (auto& shape : shapes) {
            if (shape.iscustomforce && shape.body != nullptr) {
                // Calculate force vector
                float angleRad = shape.customforceangle * b2_pi / 180.0f;
                float fx = shape.customforce * cos(angleRad);
                float fy = shape.customforce * sin(angleRad);
                b2Vec2 force(fx, fy);

                // --- Dynamically adjust damping based on decayforce flag ---
                if (shape.decayforce) {
                    shape.body->SetLinearDamping(shape.friction);
                    shape.body->SetAngularDamping(shape.friction);
                }
                else {
                    shape.body->SetLinearDamping(0.0f);
                    shape.body->SetAngularDamping(0.0f);
                }

                // --- Apply force ---
                shape.body->ApplyForceToCenter(force, true);

                if (shape.decayforce) {
                    shape.customforce *= 0.9f; // decay factor
                    if (std::abs(shape.customforce) < 0.01f) {
                        shape.customforce = 0.f;
                        shape.iscustomforce = false;
                    }
                }
            }
        }

        world.Step(timeStep, velocityIterations, positionIterations);
    }
}


void PhysicsEngine::syncShapes(std::vector<Shape>& shapes) {
    for (auto& shape : shapes) {
        if (shape.body) {
            b2Vec2 pos = shape.body->GetPosition();
            shape.position.x = pos.x * SCALE;
            shape.position.y = pos.y * SCALE;
            shape.rotation = shape.body->GetAngle() * 180.0f / b2_pi;
        }
    }
}




void PhysicsEngine::createPhysicsBody(Shape& shape) {
    if (shape.body) return;

    b2BodyDef bodyDef;
    bodyDef.type = shape.isdynamic ? b2_dynamicBody : b2_staticBody;
    bodyDef.position.Set(shape.position.x / SCALE, shape.position.y / SCALE);
    bodyDef.angle = shape.rotation * b2_pi / 180.0f;

    b2Body* body = world.CreateBody(&bodyDef);

   

    b2FixtureDef fixtureDef;
    fixtureDef.density = shape.isdynamic ? 1.0f : 0.0f;
    fixtureDef.friction = shape.friction;
    fixtureDef.restitution = 0.7f;

    // Store initial state for reset
    shape.initialPosition = bodyDef.position;
    shape.initialAngle = bodyDef.angle;

    if (shape.type == Shape::Rectangle) {
        b2PolygonShape box;
        box.SetAsBox(shape.width / 2 / SCALE, shape.height / 2 / SCALE);
        fixtureDef.shape = &box;
        body->CreateFixture(&fixtureDef);
    }
    else if (shape.type == Shape::Circle) {
        b2CircleShape circle;
        circle.m_radius = shape.radius / SCALE;
        fixtureDef.shape = &circle;
        body->CreateFixture(&fixtureDef);
    }
    else if (shape.type == Shape::Triangle) {
		b2PolygonShape triangle;
        b2Vec2 vertices[3];
        float w = shape.width / SCALE;
        float h = shape.height / SCALE;
        vertices[0].Set(-w / 2, h / 2);
        vertices[1].Set(w / 2, h / 2);
        vertices[2].Set(0, -h / 2);

        triangle.Set(vertices, 3);
        fixtureDef.shape = &triangle;
        body->CreateFixture(&fixtureDef);
    }

    shape.body = body;
}


void PhysicsEngine::updateBodyType(Shape& shape) {
    if (!shape.body) return;

    b2BodyType desiredType = shape.isdynamic ? b2_dynamicBody : b2_staticBody;
    if (shape.body->GetType() != desiredType) {
        shape.body->SetType(desiredType);
    }
}

void PhysicsEngine::deletebody(Shape& shape) {
    if (shape.body) {
        world.DestroyBody(shape.body);
        shape.body = nullptr;
    }
}


void PhysicsEngine::createRope(Rope& rope, std::vector<Shape>& shapes) {
    if (rope.joint || rope.shapeA < 0 || rope.shapeB < 0 ||
        rope.shapeA >= shapes.size() || rope.shapeB >= shapes.size()) {
        return;
    }

    Shape& shapeA = shapes[rope.shapeA];
    Shape& shapeB = shapes[rope.shapeB];

    if (!shapeA.body || !shapeB.body) {
        std::cout << "Cannot create joint: missing physics bodies/n";
        return;
    }

    // Check joint type and create appropriate joint
    if (rope.jointType == JointType::Rigid) {
        createRigidJoint(rope, shapes);
        return;
    }

  

    // For rope and pulley joints, use existing distance joint logic
    if (rope.maxLength <= 0.f) {
        if (rope.savedMaxLength > 0.f) {
            rope.maxLength = rope.savedMaxLength;
        }
        else {
            float dist = calculateDistance(shapeA, shapeB);
            rope.maxLength = dist;
            rope.savedMaxLength = dist;
        }
    }

    // Use distance joint with frequency and damping for rope/pulley
    b2DistanceJointDef jointDef;
    jointDef.bodyA = shapeA.body;
    jointDef.bodyB = shapeB.body;
    jointDef.localAnchorA.Set(0, 0);
    jointDef.localAnchorB.Set(0, 0);
    jointDef.length = rope.maxLength / SCALE;

    b2LinearStiffness(jointDef.stiffness, jointDef.damping,
        rope.frequency, rope.dampingRatio,
        jointDef.bodyA, jointDef.bodyB);

    rope.joint = world.CreateJoint(&jointDef);
}


// NEW: Calculate minimum distance for shapes to touch
float PhysicsEngine::calculateMinimumDistance(const Shape& shapeA, const Shape& shapeB) const {
    float minDist = 0.0f;

    // Calculate based on shape types
    if (shapeA.type == Shape::Circle && shapeB.type == Shape::Circle) {
        minDist = shapeA.radius + shapeB.radius;
    }
    else if (shapeA.type == Shape::Circle) {
        minDist = shapeA.radius + std::min(shapeB.width, shapeB.height) / 2.0f;
    }
    else if (shapeB.type == Shape::Circle) {
        minDist = shapeB.radius + std::min(shapeA.width, shapeA.height) / 2.0f;
    }
    else {
        // Both rectangles/triangles - use smaller dimension
        float sizeA = std::min(shapeA.width, shapeA.height) / 2.0f;
        float sizeB = std::min(shapeB.width, shapeB.height) / 2.0f;
        minDist = sizeA + sizeB;
    }

    return minDist + 5.0f; // Add small gap to prevent overlap
}

// Create a true rigid joint using weld joint
void PhysicsEngine::createRigidJoint(Rope& rope, std::vector<Shape>& shapes) {
    if (rope.joint || rope.shapeA < 0 || rope.shapeB < 0 ||
        rope.shapeA >= shapes.size() || rope.shapeB >= shapes.size()) {
        return;
    }

    Shape& shapeA = shapes[rope.shapeA];
    Shape& shapeB = shapes[rope.shapeB];

    if (!shapeA.body || !shapeB.body) return;

    // Calculate minimum distance for touching
    float minDistance = calculateMinimumDistance(shapeA, shapeB);
    rope.maxLength = minDistance; // Store for display purposes

    // Create a weld joint for truly rigid connection that prevents relative motion
    b2WeldJointDef weldDef;
    weldDef.bodyA = shapeA.body;
    weldDef.bodyB = shapeB.body;

    // Calculate proper anchor points at the edge of shapes rather than midpoint
    b2Vec2 posA = shapeA.body->GetPosition();
    b2Vec2 posB = shapeB.body->GetPosition();

    // Calculate direction vector from A to B
    b2Vec2 direction = posB - posA;
    direction.Normalize();

    // Calculate anchor points at the edges of the shapes
    b2Vec2 anchorA, anchorB;

    // For shapeA, move toward shapeB by half its size
    float sizeA = (shapeA.type == Shape::Circle) ? shapeA.radius / SCALE :
        std::min(shapeA.width, shapeA.height) / (2.0f * SCALE);
    anchorA = posA + sizeA * direction;

    // For shapeB, move toward shapeA by half its size
    float sizeB = (shapeB.type == Shape::Circle) ? shapeB.radius / SCALE :
        std::min(shapeB.width, shapeB.height) / (2.0f * SCALE);
    anchorB = posB - sizeB * direction;

    // Use the midpoint of the calculated edge points as the final anchor
    b2Vec2 finalAnchor = 0.5f * (anchorA + anchorB);

    weldDef.localAnchorA = shapeA.body->GetLocalPoint(finalAnchor);
    weldDef.localAnchorB = shapeB.body->GetLocalPoint(finalAnchor);

    // Set reference angle to maintain current relative orientation
    weldDef.referenceAngle = shapeB.body->GetAngle() - shapeA.body->GetAngle();

    // Use very high stiffness and damping for truly rigid behavior
    // This prevents individual rotation while allowing the system to rotate as one unit
    float frequency = 50.0f;     // Very high frequency for maximum stiffness
    float dampingRatio = 1.0f;   // Critical damping to prevent oscillation

    b2AngularStiffness(weldDef.stiffness, weldDef.damping,
        frequency, dampingRatio,
        weldDef.bodyA, weldDef.bodyB);

    // Create the joint and validate
    rope.joint = world.CreateJoint(&weldDef);

    if (rope.joint) {
        std::cout << "Successfully created rigid weld joint between shapes "
            << rope.shapeA << " and " << rope.shapeB
            << " - prevents individual rotation, allows system rotation" << std::endl;
    }
    else {
        std::cout << "ERROR: Failed to create rigid weld joint between shapes "
            << rope.shapeA << " and " << rope.shapeB << std::endl;
    }
}



void PhysicsEngine::deleteRope(Rope& rope) {
    if (rope.joint) {
        // Additional safety check to ensure world is still valid
        try {
            world.DestroyJoint(rope.joint);
        } catch (...) {
            // If joint destruction fails, just clear the pointer
            std::cout << "Warning: Failed to destroy joint safely\n";
        }
        rope.joint = nullptr;
    }
}


void PhysicsEngine::updateRopeParameters(Rope& rope, std::vector<Shape>& shapes) {
    if (rope.joint) {
        // Recreate joint with new parameters
        deleteRope(rope);
        createRope(rope, shapes);
    }
}

void PhysicsEngine::enableRope(Rope& rope, bool enable, std::vector<Shape>& shapes) {
    rope.isEnabled = enable;
    if (rope.joint) {
        deleteRope(rope); 
    }

    if (enable) {
        createRope(rope, shapes);
    }
}



float PhysicsEngine::calculateDistance(const Shape& shapeA, const Shape& shapeB) const {
    sf::Vector2f diff = shapeB.position - shapeA.position;
    return std::sqrt(diff.x * diff.x + diff.y * diff.y);
}

void PhysicsEngine::saveCurrentState(std::vector<Shape>& shapes, std::vector<Rope>& ropes) {
    // Clear existing saved state
    savedShapes.clear();
    savedRopes.clear();

    // Save shapes with current physics state
    for (const auto& shape : shapes) {
        Shape savedShape = shape; // Copy the shape

        // Only save Box2D state if body exists and simulation is running
        if (shape.body && !ispaused) {
            // Save current Box2D state
            savedShape.savedPosition = shape.body->GetPosition();
            savedShape.savedAngle = shape.body->GetAngle();
            savedShape.savedLinearVelocity = shape.body->GetLinearVelocity();
            savedShape.savedAngularVelocity = shape.body->GetAngularVelocity();
        }
        else {
            // If paused or no body, use current SFML position converted to Box2D units
            savedShape.savedPosition = b2Vec2(shape.position.x / SCALE, shape.position.y / SCALE);
            savedShape.savedAngle = shape.rotation * b2_pi / 180.0f;
            savedShape.savedLinearVelocity = b2Vec2(0.0f, 0.0f);
            savedShape.savedAngularVelocity = 0.0f;
        }

        // Always save current SFML state
        savedShape.savedPositionSFML = shape.position;
        savedShape.savedRotationSFML = shape.rotation;
        savedShape.savedWidth = shape.width;
        savedShape.savedHeight = shape.height;

        savedShapes.push_back(savedShape);
    }

    // Save ropes with current state
    for (const auto& rope : ropes) {
        Rope savedRope = rope; // Copy the rope

        // Save current rope properties
        savedRope.savedMaxLength = rope.maxLength;
        savedRope.savedFrequency = rope.frequency;
        savedRope.savedDampingRatio = rope.dampingRatio;
        savedRope.savedColor = rope.color;
        savedRope.savedThickness = rope.thickness;
        savedRope.savedIsEnabled = rope.isEnabled;

        // Save positions of connected shapes
        if (rope.shapeA >= 0 && rope.shapeA < static_cast<int>(shapes.size()) &&
            rope.shapeB >= 0 && rope.shapeB < static_cast<int>(shapes.size())) {
            savedRope.savedShapeAPosition = shapes[rope.shapeA].position;
            savedRope.savedShapeBPosition = shapes[rope.shapeB].position;
            savedRope.savedShapeARotation = shapes[rope.shapeA].rotation;
            savedRope.savedShapeBRotation = shapes[rope.shapeB].rotation;
        }

        savedRopes.push_back(savedRope);
    }

    savedStateExists = true;
    std::cout << "State saved: " << savedShapes.size() << " shapes, " << savedRopes.size() << " ropes\n";
}


void PhysicsEngine::restoreToSavedState(std::vector<Shape>& shapes, std::vector<Rope>& ropes) {
    if (!savedStateExists) {
        std::cout << "No saved state to restore!\n";
        return;
    }

    // CRITICAL FIX: Proper cleanup order - joints first, then bodies
    for (auto& rope : ropes) {
        if (rope.joint) {
            deleteRope(rope);
        }
    }

    for (auto& shape : shapes) {
        if (shape.body) {
            deletebody(shape);
        }
    }

    // Clear and restore shapes from saved state
    shapes.clear();
    for (const auto& savedShape : savedShapes) {
        Shape restoredShape = savedShape;

        // Restore SFML state
        restoredShape.position = savedShape.savedPositionSFML;
        restoredShape.rotation = savedShape.savedRotationSFML;
        restoredShape.width = savedShape.savedWidth;
        restoredShape.height = savedShape.savedHeight;

        // Ensure triangle properties are properly restored
        if (restoredShape.type == Shape::Triangle) {
            restoredShape.baseLength = savedShape.baseLength;
            restoredShape.angleA = savedShape.angleA;
            restoredShape.angleB = savedShape.angleB;
            // Update triangle geometry
            restoredShape.updateTriangleFromAngles();
        }

        // Reset body pointer
        restoredShape.body = nullptr;

        shapes.push_back(restoredShape);
    }

    // Clear and restore ropes from saved state
    ropes.clear();
    for (const auto& savedRope : savedRopes) {
        Rope restoredRope = savedRope;

        // Restore rope properties
        restoredRope.maxLength = savedRope.savedMaxLength;
        restoredRope.frequency = savedRope.savedFrequency;
        restoredRope.dampingRatio = savedRope.savedDampingRatio;
        restoredRope.color = savedRope.savedColor;
        restoredRope.thickness = savedRope.savedThickness;
        restoredRope.isEnabled = savedRope.savedIsEnabled;

        // Reset joint pointer
        restoredRope.joint = nullptr;

        ropes.push_back(restoredRope);
    }

    // Validate rope connections before restoring positions
    for (auto& rope : ropes) {
        if (rope.shapeA >= 0 && rope.shapeA < (int)shapes.size() &&
            rope.shapeB >= 0 && rope.shapeB < (int)shapes.size()) {

            // Only restore positions if they're valid (non-zero or explicitly saved as zero)
            bool hasValidPositionA = (rope.savedShapeAPosition.x != 0.0f || rope.savedShapeAPosition.y != 0.0f);
            bool hasValidPositionB = (rope.savedShapeBPosition.x != 0.0f || rope.savedShapeBPosition.y != 0.0f);

            if (hasValidPositionA) {
                shapes[rope.shapeA].position = rope.savedShapeAPosition;
                shapes[rope.shapeA].rotation = rope.savedShapeARotation;
            }
            if (hasValidPositionB) {
                shapes[rope.shapeB].position = rope.savedShapeBPosition;
                shapes[rope.shapeB].rotation = rope.savedShapeBRotation;
            }
        }
    }

    // Recreate physics bodies if simulation is running
    if (!ispaused) {
        for (auto& shape : shapes) {
            createPhysicsBody(shape);
            if (shape.body) {
                // Validate saved Box2D state before applying
                if (shape.savedPosition.x != 0.0f || shape.savedPosition.y != 0.0f ||
                    shape.savedAngle != 0.0f) {
                    // Apply saved Box2D state
                    shape.body->SetTransform(shape.savedPosition, shape.savedAngle);
                    shape.body->SetLinearVelocity(shape.savedLinearVelocity);
                    shape.body->SetAngularVelocity(shape.savedAngularVelocity);
                }
            }
        }

        // Recreate rope joints with validation
        for (auto& rope : ropes) {
            if (rope.shapeA >= 0 && rope.shapeA < (int)shapes.size() &&
                rope.shapeB >= 0 && rope.shapeB < (int)shapes.size() &&
                shapes[rope.shapeA].body && shapes[rope.shapeB].body) {
                createRope(rope, shapes);
            }
        }
    }

    std::cout << "State restored: " << shapes.size() << " shapes, " << ropes.size() << " ropes\n";
}






