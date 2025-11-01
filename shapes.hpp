#pragma once

#include <SFML/Graphics.hpp>
#include <imgui.h>
#include <imgui-SFML.h>
#include <vector>
#include <cmath>
#include <box2d/box2d.h>


constexpr float DEG2RAD = 3.14159265f / 180.0f;


// Tool types for the interface
enum class ToolType {
    Shape,      // Shape creation mode
    Joint       // Joint creation mode 
};

// Joint types for the joint tool
enum class JointType {
    Rope,       // Flexible rope joint
    Rigid,      // Rigid joint (fixed distance)
    Pulley      // Pulley joint
};

// Enhanced Rope/Joint structure with more parameters
struct Rope {
    int shapeA = -1;  // Index of first connected shape
    int shapeB = -1;  // Index of second connected shape
    float maxLength = 100.0f;  // Maximum rope length
    float frequency = 4.0f;    // Frequency for spring-like behavior
    float dampingRatio = 0.5f; // Damping ratio
    bool isEnabled = true;     // Joint enabled/disabled
    b2Joint* joint = nullptr;  // Box2D joint

    // Visual properties
    sf::Color color = sf::Color::Yellow;
    float thickness = 2.0f;

	JointType jointType = JointType::Rope; // Type of joint (Rope, Rigid, Pulley)

    //save state for reset functionality
    float savedMaxLength = 100.0f;
    float savedFrequency = 4.0f;
    float savedDampingRatio = 0.5f;
    sf::Color savedColor = sf::Color::Yellow;
    float savedThickness = 2.0f;
    bool savedIsEnabled = true;

    // NEW: Save the positions of connected shapes when rope was created/paused
    sf::Vector2f savedShapeAPosition;
    sf::Vector2f savedShapeBPosition;
    float savedShapeARotation = 0.0f;
    float savedShapeBRotation = 0.0f;

	float ratio = 1.0f; // Ratio for pulley joint, default to 1.0 (no change)

    b2Vec2 anchorAWorld;
    b2Vec2 anchorBWorld;
    b2Vec2 groundAnchorA;
    b2Vec2 groundAnchorB;


	};


struct Shape {
    enum Type { Blank, Rectangle, Circle, Triangle } type;

    sf::Vector2f position;

    // Used for rectangle and circle
    float width = 50.f;
    float height = 50.f;
    float radius = 25.f;

    bool isdynamic = true; //to check body is dynamic or not
    //for custom force
    bool iscustomforce = false;
    float customforce = 0.f;//magnitude of custom force
    float customforceangle = 0.f; // angle of custom force in degrees

    // Used for rotation fo shape
    float rotation = 0.f;
	
    // Triangle-specific
    float baseLength = 100.f;     // length of AB
    float angleA = 60.f;          // angle at point A
    float angleB = 60.f;          // angle at point B

    // Computed triangle points in world space
    sf::Vector2f A, B, C;

  
    float friction = 0.3f;
    float density = 1.0f;
    float restituton = 0.5f; // Restitution for bounciness
    b2Body* body = nullptr;



	// Save state for reset functionality
    b2Vec2 savedPosition;
    float savedAngle = 0.f;
    b2Vec2 savedLinearVelocity = b2Vec2(0.f, 0.f);
    float savedAngularVelocity = 0.f;
    float savedWidth = 50.f;
    float savedHeight = 50.f;
    sf::Vector2f savedPositionSFML;
    float savedRotationSFML = 0.f;


    bool decayforce = false;
   

    //reset button variables
    b2Vec2 initialPosition;
    float initialAngle;

    void updateTriangleFromAngles() {
        if (type != Triangle) return;

        float angleC = 180.f - angleA - angleB;

        // Convert to radians
        float aRad = angleA * DEG2RAD;
        float bRad = angleB * DEG2RAD;
        float cRad = angleC * DEG2RAD;

        // Points A and B on base
        A = sf::Vector2f(-baseLength / 2.f, 0.f);
        B = sf::Vector2f(baseLength / 2.f, 0.f);

        // Use Law of Sines to find length of side AC and BC
        float sideAC = (baseLength * std::sin(aRad)) / std::sin(cRad);
        float h = sideAC * std::sin(bRad); // height of triangle

        // C position is found by going up from midpoint of AB
        float xOffset = (baseLength / 2.f) - (sideAC * std::cos(bRad));
        C = sf::Vector2f(xOffset, -h); // top point

        // Apply triangle center position
        A += position;
        B += position;
        C += position;
    }

    bool contains(const sf::Vector2f& point) const {
        if (type == Triangle) {
            // Always update triangle points before hit test
            const_cast<Shape*>(this)->updateTriangleFromAngles();
            return pointInTriangle(point, A, B, C);
        }
        else if (type == Rectangle) {
            sf::FloatRect rect(position.x - width / 2, position.y - height / 2, width, height);
            return rect.contains(point);
        }
        else if (type == Circle) {
            float dx = point.x - position.x;
            float dy = point.y - position.y;
            return dx * dx + dy * dy <= radius * radius;
        }
        return false;
    }

private:
    static bool pointInTriangle(const sf::Vector2f& pt, const sf::Vector2f& a, const sf::Vector2f& b, const sf::Vector2f& c) {
        float dX = pt.x - c.x;
        float dY = pt.y - c.y;
        float dX21 = c.x - b.x;
        float dY12 = b.y - c.y;
        float D = dY12 * (a.x - c.x) + dX21 * (a.y - c.y);
        float s = dY12 * dX + dX21 * dY;
        float t = (c.y - a.y) * dX + (a.x - c.x) * dY;
        if (D < 0) return s <= 0 && t <= 0 && s + t >= D;
        return s >= 0 && t >= 0 && s + t <= D;
    }
};

extern std::vector<Shape> shapes;
extern std::vector<Rope> ropes;
extern Shape::Type currentShapeType;
extern bool isDragging;
extern int selectedShapeIndex;
extern sf::Vector2f dragOffset;

// Enhanced tool system
extern ToolType currentTool;
extern bool isCreatingRope;
extern int ropeConnectionCount;
extern int firstConnectedShape;
extern int selectedRopeIndex;

// Cursor management
extern sf::Cursor defaultCursor;
extern sf::Cursor crosshairCursor;
