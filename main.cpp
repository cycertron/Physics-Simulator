#include <SFML/Graphics.hpp>
#include <iostream>
#ifdef _WIN32
#include <windows.h>
#include <dwmapi.h>
#pragma comment(lib, "dwmapi.lib")
#endif
#include "sidepanel.hpp"
#include "imgui.h"
#include "imgui-SFML.h"
#include "shapes.hpp"
#include "physics.hpp"
#include "uidesign.hpp"

void enableDarkTitleBar(sf::RenderWindow& window, bool dark)
{
#ifdef _WIN32
    HWND hwnd = static_cast<HWND>(window.getSystemHandle());
    BOOL useDark = dark ? TRUE : FALSE;
    ::DwmSetWindowAttribute(hwnd, 20, &useDark, sizeof(useDark));
#else
    (void)window; (void)dark;  // dark title bar is a Windows-only cosmetic feature
#endif
}

// Global variables
std::vector<Shape> shapes;
std::vector<Rope> ropes;
Shape::Type currentShapeType = Shape::Rectangle;
bool isDragging = false;
int selectedShapeIndex = -1;
sf::Vector2f dragOffset;
int selectedTool = 0;

// Enhanced tool system
ToolType currentTool = ToolType::Shape;
bool isCreatingRope = false;
int ropeConnectionCount = 0;
int firstConnectedShape = -1;
int selectedRopeIndex = -1;

// Joint type selection
JointType currentJointType = JointType::Rope;
bool ropeJointEnabled = true;
bool rigidJointEnabled = false;

// Cursor management
sf::Cursor defaultCursor;
sf::Cursor crosshairCursor;

// Helper function to select rope by clicking on it
int findRopeUnderMouse(const sf::Vector2f& mousePos) {
    const float clickTolerance = 10.0f;

    for (int i = 0; i < (int)ropes.size(); ++i) {
        const Rope& rope = ropes[i];
        if (rope.shapeA >= 0 && rope.shapeA < shapes.size() &&
            rope.shapeB >= 0 && rope.shapeB < shapes.size()) {

            sf::Vector2f posA = shapes[rope.shapeA].position;
            sf::Vector2f posB = shapes[rope.shapeB].position;

            // Calculate distance from point to line
            sf::Vector2f line = posB - posA;
            sf::Vector2f pointToA = mousePos - posA;

            float lineLength = std::sqrt(line.x * line.x + line.y * line.y);
            if (lineLength < 0.1f) continue;

            float t = (pointToA.x * line.x + pointToA.y * line.y) / (lineLength * lineLength);
            t = std::max(0.0f, std::min(1.0f, t));

            sf::Vector2f closest = posA + t * line;
            sf::Vector2f diff = mousePos - closest;
            float distance = std::sqrt(diff.x * diff.x + diff.y * diff.y);

            if (distance <= clickTolerance) {
                return i;
            }
        }
    }
    return -1;
}


int main()
{
    sf::RenderWindow window(sf::VideoMode::getDesktopMode(), "Physics Simulator", sf::Style::Default);
    window.setFramerateLimit(60);

    enableDarkTitleBar(window, true);
    ImGui::SFML::Init(window);
    ApplyDarkTheme();

    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->AddFontDefault();

    ImFont* customFont = io.Fonts->AddFontFromFileTTF("resources/fonts/open.ttf", 18.0f);

    if (!customFont) {
        std::cerr << "Failed to load font!" << std::endl;
    }
    else {
        ImGui::SFML::UpdateFontTexture();
    }

    // Initialize cursors
    defaultCursor.loadFromSystem(sf::Cursor::Arrow);
    crosshairCursor.loadFromSystem(sf::Cursor::Cross);

    sidepanel slidingPanel(360.f, sf::VideoMode::getDesktopMode().height);
    sf::Clock clock;

    // Shapes and UI variables
     int selectedShape = 0;
     static float gravity = 0.0f;

    // Initialize physics engine
    PhysicsEngine physics;

    while (window.isOpen()) {
        float deltaTime = clock.restart().asSeconds();
        sf::Event event;
        while (window.pollEvent(event)) {
            ImGui::SFML::ProcessEvent(event);

            if (event.type == sf::Event::Closed)
                window.close();

            if (event.type == sf::Event::MouseButtonPressed) {
                sf::Vector2f mousePos = window.mapPixelToCoords(sf::Mouse::getPosition(window));

                if (!slidingPanel.isSliding() && slidingPanel.isButtonClicked(mousePos))
                {
                    slidingPanel.toggle();
                }

                if (event.mouseButton.button == sf::Mouse::Right) {
                    // Right click behavior depends on current tool
                    if (currentTool == ToolType::Joint && isCreatingRope) {  
                        // Cancel rope creation
                        isCreatingRope = false;
                        ropeConnectionCount = 0;
                        firstConnectedShape = -1;
                        window.setMouseCursor(crosshairCursor);
                    }
                    else {
                        // Normal right click - select shape or rope
                        selectedShapeIndex = -1;
                        selectedRopeIndex = -1;

                        // Try to select a shape first
                        for (int i = (int)shapes.size() - 1; i >= 0; --i) {
                            if (shapes[i].contains(mousePos)) {
                                selectedShapeIndex = i;
                                break;
                            }
                        }

                        // If no shape selected, try to select a rope
                        if (selectedShapeIndex == -1) {
                            selectedRopeIndex = findRopeUnderMouse(mousePos);
                        }
                    }
                }
                else if (event.mouseButton.button == sf::Mouse::Left) {
                    // Check if ImGui wants the mouse input (clicking on UI elements)
                    ImGuiIO& io = ImGui::GetIO();
                    bool imguiWantsMouse = io.WantCaptureMouse;

                    // Check if click is on the sidebar area
                    bool clickOnSidebar = false;
                    if (slidingPanel.isVisible() || slidingPanel.isSliding()) {
                        float sidebarX = slidingPanel.getposition();
                        float sidebarWidth = slidingPanel.getWidth();
                        sf::Vector2i pixelPos = sf::Mouse::getPosition(window);
                        clickOnSidebar = (pixelPos.x >= sidebarX && pixelPos.x <= sidebarX + sidebarWidth);
                    }

                    // Only handle selection if ImGui doesn't want the mouse and not clicking on sidebar
                    if (!imguiWantsMouse && !clickOnSidebar) {
                        if (currentTool == ToolType::Joint && isCreatingRope) {  
                            // Handle joint creation
                            int clickedShapeIndex = -1;
                            for (int i = (int)shapes.size() - 1; i >= 0; --i) {
                                if (shapes[i].contains(mousePos)) {
                                    clickedShapeIndex = i;
                                    break;
                                }
                            }

                            if (clickedShapeIndex != -1) {
                                if (ropeConnectionCount == 0) {
                                    firstConnectedShape = clickedShapeIndex;
                                    ropeConnectionCount = 1;
                                }
                                else if (ropeConnectionCount == 1 && clickedShapeIndex != firstConnectedShape) {
                                    Rope newRope;
                                    newRope.shapeA = firstConnectedShape;
                                    newRope.shapeB = clickedShapeIndex;

                                    float distance = physics.calculateDistance(shapes[firstConnectedShape], shapes[clickedShapeIndex]);

                                    // Set joint properties based on selected joint type
                                    // Set joint properties based on selected joint type
                                    switch (currentJointType) {
                                    case JointType::Rope:
                                        newRope.maxLength = distance;
                                        newRope.frequency = 4.0f;
                                        newRope.dampingRatio = 0.5f;
                                        newRope.color = sf::Color::Yellow;
                                        newRope.jointType = JointType::Rope;  // Store type
                                        break;
                                    case JointType::Rigid:
                                        newRope.maxLength = distance;
                                        newRope.frequency = 30.0f;
                                        newRope.dampingRatio = 0.9f;
                                        newRope.color = sf::Color::Blue;
                                        newRope.jointType = JointType::Rigid;  // Store type
                                        break;
                                    case JointType::Pulley:
                                        newRope.maxLength = distance;
                                        newRope.frequency = 0.0f;
                                        newRope.dampingRatio = 0.0f;
                                        newRope.ratio = 1.0f;
                                        newRope.color = sf::Color::Green;
                                        newRope.jointType = JointType::Pulley;  // Store type
                                        break;
                                    }


                                    // Save initial state when rope is created
                                    newRope.savedMaxLength = newRope.maxLength;
                                    newRope.savedFrequency = newRope.frequency;
                                    newRope.savedDampingRatio = newRope.dampingRatio;
                                    newRope.savedColor = newRope.color;
                                    newRope.savedThickness = newRope.thickness;
                                    newRope.savedIsEnabled = newRope.isEnabled;

                                    // Save initial positions of connected shapes
                                    newRope.savedShapeAPosition = shapes[firstConnectedShape].position;
                                    newRope.savedShapeBPosition = shapes[clickedShapeIndex].position;
                                    newRope.savedShapeARotation = shapes[firstConnectedShape].rotation;
                                    newRope.savedShapeBRotation = shapes[clickedShapeIndex].rotation;

                                    ropes.push_back(newRope);
                                    selectedRopeIndex = (int)ropes.size() - 1;

                                    // Switch to shape tool after joint creation
                                    ropeConnectionCount = 0;
                                    firstConnectedShape = -1;
                                    currentTool = ToolType::Shape;
                                    selectedTool = 0;
                                    window.setMouseCursor(defaultCursor);
                                }
                            }
                        }
                        else if (currentTool == ToolType::Shape) {
                            // Reset selections first
                            selectedShapeIndex = -1;
                            selectedRopeIndex = -1;
                            isDragging = false;

                            // Try to select a rope first (higher priority)
                            selectedRopeIndex = findRopeUnderMouse(mousePos);

                            // If no rope selected, try to select a shape
                            if (selectedRopeIndex == -1) {
                                for (int i = (int)shapes.size() - 1; i >= 0; --i) {
                                    if (shapes[i].contains(mousePos)) {
                                        selectedShapeIndex = i;
                                        dragOffset = shapes[i].position - mousePos;
                                        isDragging = true;
                                        break;
                                    }
                                }
                            }
                        }
                    }
                }


            }

            if (event.type == sf::Event::MouseButtonReleased && event.mouseButton.button == sf::Mouse::Left) {
                isDragging = false;
            }
        }

        // Dragging (only in shape mode)
        if (isDragging && selectedShapeIndex != -1 && currentTool == ToolType::Shape) {
            sf::Vector2f mousePos = window.mapPixelToCoords(sf::Mouse::getPosition(window));
            shapes[selectedShapeIndex].position = mousePos + dragOffset;
        }

        ImGui::SFML::Update(window, sf::seconds(deltaTime));
        slidingPanel.update(deltaTime);

        // Draw UI panel if visible or sliding
        if (slidingPanel.isVisible() || slidingPanel.isSliding())
        {
            float x = slidingPanel.getposition();

            ImGui::SetNextWindowPos(ImVec2(x, 0));
            ImGui::SetNextWindowSize(ImVec2(slidingPanel.getWidth(), (float)window.getSize().y));

            ImGui::Begin("Side Panel", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse);

            if (customFont) ImGui::PushFont(customFont);

            ImGui::Text("CONTROL PANEL");
            ImGui::Dummy(ImVec2(0.0f, 10.0f));
            ImGui::Separator();

            ImGui::Text("Gravity:");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(190.f);
            ImGui::SliderFloat("##Gravity", &gravity, -10.0f, 10.0f, "%.2f");
            ImGui::SameLine();
            ImGui::Text("m/s^2");
            ImGui::Separator();


            ImGui::Dummy(ImVec2(0.0f, 10.0f));

            // Tool selection
            ImGui::Text("Tools:");
            const char* toolNames[] = { "Shape Tool", "Joint Tool" };  // Updated name

            if (ImGui::BeginCombo("Tool", toolNames[selectedTool]))
            {
                for (int i = 0; i < IM_ARRAYSIZE(toolNames); i++)
                {
                    bool is_selected = (selectedTool == i);
                    if (ImGui::Selectable(toolNames[i], is_selected)) {
                        selectedTool = i;
                        currentTool = static_cast<ToolType>(i);

                        // Handle tool switching
                        if (currentTool == ToolType::Joint) {  
                            isCreatingRope = true;
                            ropeConnectionCount = 0;
                            firstConnectedShape = -1;
                            window.setMouseCursor(crosshairCursor);
                        }
                        else {
                            isCreatingRope = false;
                            ropeConnectionCount = 0;
                            firstConnectedShape = -1;
                            window.setMouseCursor(defaultCursor);
                        }
                    }

                    if (is_selected)
                        ImGui::SetItemDefaultFocus();
                }
                ImGui::EndCombo();
            }

            ImGui::Separator();

            // Show current tool status and joint type selection
            if (currentTool == ToolType::Joint) {
                ImGui::TextColored(ImVec4(0, 1, 0, 1), "JOINT MODE ACTIVE");

                // Joint type selection checkboxes
                ImGui::Text("Joint Types:");

                if (ImGui::Checkbox("Rope Joint", &ropeJointEnabled)) {
                    if (ropeJointEnabled) {
                        currentJointType = JointType::Rope;
                        rigidJointEnabled = false;
                       
                    }
                }

                if (ImGui::Checkbox("Rigid Joint", &rigidJointEnabled)) {
                    if (rigidJointEnabled) {
                        currentJointType = JointType::Rigid;
                        ropeJointEnabled = false;
                       
                    }
                }

                

                // Display current joint type
                const char* jointTypeNames[] = { "Rope", "Rigid"};
                ImGui::Text("Selected: %s Joint", jointTypeNames[static_cast<int>(currentJointType)]);

                if (ropeConnectionCount == 0) {
                    ImGui::Text("Click first shape to connect");
                }
                else if (ropeConnectionCount == 1) {
                    ImGui::Text("Click second shape to connect");
                    ImGui::Text("First shape: %d", firstConnectedShape);
                }
                ImGui::Text("Right-click to cancel current");
                ImGui::Separator();
            }


            // Shape creation (only when in shape tool mode)
            if (currentTool == ToolType::Shape) {
                ImGui::Text("Shapes:");
                const char* shapeNames[] = { "Blank", "Rectangle", "Circle", "Triangle" };

                if (ImGui::BeginCombo("Shape", shapeNames[selectedShape]))
                {
                    for (int i = 0; i < IM_ARRAYSIZE(shapeNames); i++)
                    {
                        bool is_selected = (selectedShape == i);
                        if (ImGui::Selectable(shapeNames[i], is_selected))
                            selectedShape = i;

                        if (is_selected)
                            ImGui::SetItemDefaultFocus();

                        ImDrawList* draw_list = ImGui::GetWindowDrawList();
                        ImVec2 itemMin = ImGui::GetItemRectMin();
                        ImVec2 itemSize = ImGui::GetItemRectSize();
                        ImVec2 center(itemMin.x + 200, itemMin.y + itemSize.y * 0.5f);

                        switch (i)
                        {
                        case 1:
                            draw_list->AddRectFilled(ImVec2(center.x - 8, center.y - 6), ImVec2(center.x + 8, center.y + 6), IM_COL32(137, 148, 153, 255));
                            break;
                        case 2:
                            draw_list->AddCircleFilled(center, 7, IM_COL32(137, 148, 153, 255), 12);
                            break;
                        case 3:
                            draw_list->AddTriangleFilled(
                                ImVec2(center.x, center.y - 7),
                                ImVec2(center.x - 7, center.y + 6),
                                ImVec2(center.x + 7, center.y + 6),
                                IM_COL32(137, 148, 153, 255));
                            break;
                        }

                        ImGui::Dummy(ImVec2(0, 20));
                    }

                    ImGui::EndCombo();
                }

                static int prevSelectedShape = -1;
                if (selectedShape != prevSelectedShape && selectedShape >= 0) {
                    Shape newShape;
                    newShape.type = static_cast<Shape::Type>(selectedShape);
                    newShape.position = sf::Vector2f(window.getSize().x / 2.f, window.getSize().y / 2.f);

                    if (newShape.type == Shape::Blank) {
                        newShape.width = 0.f;
                        newShape.height = 0.f;
                        newShape.radius = 0.f;
                        newShape.rotation = 0.f;
                    }
                    else if (newShape.type == Shape::Rectangle || newShape.type == Shape::Triangle) {
                        newShape.width = 80.f;
                        newShape.height = 60.f;
                        newShape.rotation = 0.f;
                    }
                    else if (newShape.type == Shape::Circle) {
                        newShape.radius = 30.f;
                        newShape.rotation = 0.f;
                    }

                    newShape.savedPositionSFML = newShape.position;
                    newShape.savedRotationSFML = newShape.rotation;
                    newShape.savedWidth = newShape.width;
                    newShape.savedHeight = newShape.height;

                    // Initialize Box2D saved state with sensible defaults
                    newShape.savedPosition = b2Vec2(newShape.position.x / 30.0f, newShape.position.y / 30.0f);
                    newShape.savedAngle = newShape.rotation * 3.14159f / 180.0f;
                    newShape.savedLinearVelocity = b2Vec2(0.0f, 0.0f);
                    newShape.savedAngularVelocity = 0.0f;


                    shapes.push_back(newShape);
                    selectedShapeIndex = (int)shapes.size() - 1;
                    prevSelectedShape = selectedShape;
                }

                ImGui::Separator();
            }

            // Shape properties
            if (selectedShapeIndex >= 0 && selectedShapeIndex < (int)shapes.size()) {
                ImGui::Text("SHAPE PROPERTIES");
                Shape& s = shapes[selectedShapeIndex];

                switch (s.type) {
                case Shape::Blank:
                    ImGui::Text("No shape selected");
                    break;
                case Shape::Rectangle:
                    ImGui::Text("Width:");
                    ImGui::SameLine();
                    ImGui::SetNextItemWidth(150);
                    ImGui::SliderFloat("##Width", &s.width, 1.0f, 5000.0f, "%.1f");
                    ImGui::SameLine();
                    ImGui::Text("m");

                    ImGui::Text("Height:");
                    ImGui::SameLine();
                    ImGui::SetNextItemWidth(150);
                    ImGui::SliderFloat("##Height", &s.height, 1.0f, 1000.0f, "%.1f");
                    ImGui::SameLine();
                    ImGui::Text("m");

                    ImGui::Text("Shape Orientation:");
                    ImGui::SameLine();
                    ImGui::SetNextItemWidth(150.f);
                    ImGui::InputFloat("##Rotate", &s.rotation, 1.0f, 10.0f, "%.2f");
                    ImGui::SameLine();
                    ImGui::Text("deg");

                    ImGui::Text("Friction Coefficient");
                    ImGui::SameLine();
                    ImGui::SetNextItemWidth(190.f);
                    ImGui::SliderFloat("##friction", &s.friction, 0.0f, 1.0f, "%.2f");
                    ImGui::SameLine();

                    ImGui::Separator();

                    if (ImGui::Checkbox("Custom Force", &s.iscustomforce));
                    if (s.iscustomforce) {
                        ImGui::Text("Custom Force Magnitude:");
                        ImGui::SameLine();
                        ImGui::SetNextItemWidth(150.f);
                        ImGui::InputFloat("##CustomForce", &s.customforce, 0.1f, 1.0f, "%.2f");
                        ImGui::SameLine();
                        ImGui::Text("N");
                        ImGui::Text("Custom Force Angle:");
                        ImGui::SameLine();
                        ImGui::SetNextItemWidth(150.f);
                        ImGui::InputFloat("##CustomForceAngle", &s.customforceangle, 1.0f, 10.0f, "%.2f");
                        ImGui::SameLine();
                        ImGui::Text("deg");
                    }
                    ImGui::Checkbox("Use Decay Force", &s.decayforce);

                    if (ImGui::Checkbox("Dynamic", &s.isdynamic)) {
                        physics.updateBodyType(s);
                    }
                    break;

                case Shape::Circle:
                    ImGui::Text("Radius:");
                    ImGui::SameLine();
                    ImGui::SetNextItemWidth(150);
                    ImGui::SliderFloat("##Radius", &s.radius, 1.0f, 1000.0f, "%.2f");
                    ImGui::SameLine();
                    ImGui::Text("m");

                    ImGui::Text("Friction Coefficient:");
                    ImGui::SameLine();
                    ImGui::SetNextItemWidth(190.f);
                    ImGui::SliderFloat("##friction", &s.friction, 0.0f, 1.0f, "%.2f");
                    ImGui::SameLine();
                    ImGui::Separator();

                    if (ImGui::Checkbox("Custom Force", &s.iscustomforce));
                    if (s.iscustomforce) {
                        ImGui::Text("Custom Force Magnitude:");
                        ImGui::SameLine();
                        ImGui::SetNextItemWidth(150.f);
                        ImGui::InputFloat("##CustomForce", &s.customforce, 0.1f, 1.0f, "%.2f");
                        ImGui::SameLine();
                        ImGui::Text("N");
                        ImGui::Text("Custom Force Angle:");
                        ImGui::SameLine();
                        ImGui::SetNextItemWidth(150.f);
                        ImGui::InputFloat("##CustomForceAngle", &s.customforceangle, 1.0f, 10.0f, "%.2f");
                        ImGui::SameLine();
                        ImGui::Text("deg");
                    }
                    ImGui::Checkbox("Use Decay Force", &s.decayforce);

                    if (ImGui::Checkbox("Dynamic", &s.isdynamic)) {
                        physics.updateBodyType(s);
                    }
                    break;

                case Shape::Triangle:
                    ImGui::SliderFloat("Base Length", &s.baseLength, 10.f, 300.f);
                    ImGui::SliderFloat("Angle A", &s.angleA, 1.f, 178.f);
                    ImGui::SliderFloat("Angle B", &s.angleB, 1.f, 178.f);

                    ImGui::Text("Friction Coefficient:");
                    ImGui::SameLine();
                    ImGui::SetNextItemWidth(190.f);
                    ImGui::SliderFloat("##friction", &s.friction, 0.0f, 1.0f, "%.2f");
                    ImGui::SameLine();

                    ImGui::Separator();

                    if (s.angleA + s.angleB >= 179.9f) {
                        ImGui::TextColored(ImVec4(1, 0, 0, 1), "Invalid: Angles must sum to < 180");
                    }
                    else {
                        s.updateTriangleFromAngles();
                    }

                    ImGui::Text("Shape Orientation:");
                    ImGui::SameLine();
                    ImGui::SetNextItemWidth(150.f);
                    ImGui::InputFloat("##Rotate", &s.rotation, 1.0f, 10.0f, "%.2f");
                    ImGui::SameLine();
                    ImGui::Text("deg");

                    if (ImGui::Checkbox("Custom Force", &s.iscustomforce));
                    if (s.iscustomforce) {
                        ImGui::Text("Custom Force Magnitude:");
                        ImGui::SameLine();
                        ImGui::SetNextItemWidth(150.f);
                        ImGui::InputFloat("##CustomForce", &s.customforce, 0.1f, 1.0f, "%.2f");
                        ImGui::SameLine();
                        ImGui::Text("N");
                        ImGui::Text("Custom Force Angle:");
                        ImGui::SameLine();
                        ImGui::SetNextItemWidth(150.f);
                        ImGui::InputFloat("##CustomForceAngle", &s.customforceangle, 1.0f, 10.0f, "%.2f");
                        ImGui::SameLine();
                        ImGui::Text("deg");
                    }
                    ImGui::Checkbox("Use Decay Force", &s.decayforce);

                    if (ImGui::Checkbox("Dynamic", &s.isdynamic)) {
                        physics.updateBodyType(s);
                    }
                    break;
                }

                // Delete Shape button
                if (ImGui::Button("Delete Shape")) {
                    int shapeToDelete = selectedShapeIndex;

                    // Add bounds checking FIRST
                    if (shapeToDelete < 0 || shapeToDelete >= static_cast<int>(shapes.size())) {
                        selectedShapeIndex = -1;
                        break; // Skip this frame, don't exit program
                    }

                    // Delete any ropes connected to this shape FIRST
                    for (int i = static_cast<int>(ropes.size()) - 1; i >= 0; --i) {
                        if (ropes[i].shapeA == shapeToDelete || ropes[i].shapeB == shapeToDelete) {
                            physics.deleteRope(ropes[i]);
                            ropes.erase(ropes.begin() + i);
                            // If the deleted rope was selected, deselect it
                            if (selectedRopeIndex == i) {
                                selectedRopeIndex = -1;
                            }
                            else if (selectedRopeIndex > i) {
                                selectedRopeIndex--;
                            }
                        }
                    }

                    // THEN delete the Box2D body (only once!)
                    physics.deletebody(shapes[shapeToDelete]);

                    // Update rope indices for shapes after the deleted one
                    for (auto& rope : ropes) {
                        if (rope.shapeA > shapeToDelete) rope.shapeA--;
                        if (rope.shapeB > shapeToDelete) rope.shapeB--;
                    }

                    // Reset rope creation state if we were in the middle of creating a rope
                    if (currentTool == ToolType::Joint) {
                        if (firstConnectedShape == shapeToDelete) {
                            isCreatingRope = true;
                            ropeConnectionCount = 0;
                            firstConnectedShape = -1;
                        }
                        else if (firstConnectedShape > shapeToDelete) {
                            firstConnectedShape--;
                        }
                    }

                    // Delete the shape from the vector
                    shapes.erase(shapes.begin() + shapeToDelete);

                    // Reset all selection states
                    selectedShapeIndex = -1;
                    isDragging = false;
                }
            }

            // Joint properties (Updated from "Rope properties")
            if (selectedRopeIndex >= 0 && selectedRopeIndex < static_cast<int>(ropes.size())) {
                ImGui::Text("JOINT PROPERTIES");  // Updated text

                Rope& rope = ropes[selectedRopeIndex];

                // Rope detection
                const char* jointTypeName = "Unknown";
                switch (rope.jointType) {
                case JointType::Rope:   jointTypeName = "Rope Joint"; break;
                case JointType::Rigid:  jointTypeName = "Rigid Joint"; break;
                case JointType::Pulley: jointTypeName = "Pulley Joint"; break;
                default: jointTypeName = "Unknown"; break;
                }


					ImGui::Text("Type: %s", jointTypeName);
                    ImGui::Text("Connected Shapes: %d <-> %d", rope.shapeA, rope.shapeB);

                    // Enable/Disable rope
                    if (ImGui::Checkbox("Enabled", &rope.isEnabled)) {
                        physics.enableRope(rope, rope.isEnabled, shapes);
                    }

                    ImGui::Text("Max Length:");
                    ImGui::SameLine();
                    ImGui::SetNextItemWidth(150);
                    if (ImGui::SliderFloat("##RopeLength", &rope.maxLength, 10.0f, 500.0f, "%.1f")) {
                        physics.updateRopeParameters(rope, shapes);
                    }
                    ImGui::SameLine();
                    ImGui::Text("px");

                    ImGui::Text("Frequency:");
                    ImGui::SameLine();
                    ImGui::SetNextItemWidth(150);
                    if (ImGui::SliderFloat("##RopeFrequency", &rope.frequency, 0.1f, 50.0f, "%.2f")) {
                        physics.updateRopeParameters(rope, shapes);
                    }
                    ImGui::SameLine();
                    ImGui::Text("Hz");

                    ImGui::Text("Damping Ratio:");
                    ImGui::SameLine();
                    ImGui::SetNextItemWidth(150);
                    if (ImGui::SliderFloat("##RopeDamping", &rope.dampingRatio, 0.0f, 1.0f, "%.2f")) {
                        physics.updateRopeParameters(rope, shapes);
                    }

                    ImGui::Text("Rope Color:");
                    float color[3] = { rope.color.r / 255.0f, rope.color.g / 255.0f, rope.color.b / 255.0f };
                    if (ImGui::ColorEdit3("##RopeColor", color)) {
                        rope.color.r = (sf::Uint8)(color[0] * 255);
                        rope.color.g = (sf::Uint8)(color[1] * 255);
                        rope.color.b = (sf::Uint8)(color[2] * 255);
                    }

                    ImGui::Text("Thickness:");
                    ImGui::SameLine();
                    ImGui::SetNextItemWidth(150);
                    ImGui::SliderFloat("##RopeThickness", &rope.thickness, 1.0f, 10.0f, "%.1f");

                    if (ImGui::Button("Delete Rope")) {
                        physics.deleteRope(rope);
                        ropes.erase(ropes.begin() + selectedRopeIndex);
                        selectedRopeIndex = -1;
                    }

                    ImGui::Separator();
            }

                
                // Pause/Resume button
                if (ImGui::Button(physics.ispaused ? "Resume Simulation" : "Pause Simulation")) {
                    physics.ispaused = !physics.ispaused;

                    if (physics.ispaused) {
                        // Delete rope joints FIRST, before destroying bodies
                        for (auto& rope : ropes) {
                            if (rope.joint) {
                                physics.deleteRope(rope);
                            }
                        }

                        // THEN delete shape bodies
                        for (auto& shape : shapes) {
                            if (shape.body) {
                                physics.deletebody(shape);
                            }
                        }
                    }
                    else {
                        // Recreate all shape bodies when resuming
                        for (auto& shape : shapes) {
                            physics.createPhysicsBody(shape);
                        }

                        // Recreate rope joints with PRESERVED maxLength
                        for (auto& rope : ropes) {
                            // Ensure maxLength is preserved from before pause
                            if (rope.maxLength <= 0.0f && rope.savedMaxLength > 0.0f) {
                                rope.maxLength = rope.savedMaxLength;
                            }
                            physics.createRope(rope, shapes);
                        }

                        // Save state AFTER recreation
                        for (auto& shape : shapes) {
                            if (shape.body) {
                                shape.savedPosition = shape.body->GetPosition();
                                shape.savedAngle = shape.body->GetAngle();
                                shape.savedLinearVelocity = shape.body->GetLinearVelocity();
                                shape.savedAngularVelocity = shape.body->GetAngularVelocity();
                            }

                            shape.savedPositionSFML = shape.position;
                            shape.savedRotationSFML = shape.rotation;
                            shape.savedWidth = shape.width;
                            shape.savedHeight = shape.height;
                        }

                        // Save rope state (positions of connected shapes)
                        for (auto& rope : ropes) {
                            if (rope.shapeA >= 0 && rope.shapeA < (int)shapes.size() &&
                                rope.shapeB >= 0 && rope.shapeB < (int)shapes.size()) {
                                rope.savedShapeAPosition = shapes[rope.shapeA].position;
                                rope.savedShapeBPosition = shapes[rope.shapeB].position;
                                rope.savedShapeARotation = shapes[rope.shapeA].rotation;
                                rope.savedShapeBRotation = shapes[rope.shapeB].rotation;
                            }
                        }
                    }
                }



                // Save State button (only visible when paused)
                if (physics.ispaused) {
                    ImGui::SameLine();
                    if (ImGui::Button("Save State")) {
                        physics.saveCurrentState(shapes, ropes);
                    }
                }

                // Single Reset Simulation button
                if (ImGui::Button("Reset Simulation")) {
                    if (physics.hasSavedState()) {
                        // Restore to manually saved state if available
                        physics.restoreToSavedState(shapes, ropes);
                    }
                    else {
                        // existing reset logic if no saved state
                        for (auto& shape : shapes) {
                            // Destroy existing physics body first
                            if (shape.body) {
                                physics.deletebody(shape);
                            }

                            // Reset SFML properties to saved state
                            shape.width = shape.savedWidth;
                            shape.height = shape.savedHeight;
                            shape.position = shape.savedPositionSFML;
                            shape.rotation = shape.savedRotationSFML;

                            if (shape.type == Shape::Triangle)
                                shape.updateTriangleFromAngles();
                        }

                        for (auto& rope : ropes) {
                            // Validate rope indices
                            if (rope.shapeA < 0 || rope.shapeA >= (int)shapes.size() ||
                                rope.shapeB < 0 || rope.shapeB >= (int)shapes.size()) {
                                continue;
                            }

                            // Reset rope properties
                            if (rope.savedMaxLength > 0.0f) {
                                rope.maxLength = rope.savedMaxLength;
                            }
                            if (rope.savedFrequency > 0.0f) {
                                rope.frequency = rope.savedFrequency;
                            }
                            if (rope.savedDampingRatio >= 0.0f) {
                                rope.dampingRatio = rope.savedDampingRatio;
                            }
                            rope.color = rope.savedColor;
                            if (rope.savedThickness > 0.0f) {
                                rope.thickness = rope.savedThickness;
                            }
                            rope.isEnabled = rope.savedIsEnabled;

                            bool hasValidSavedPositions =
                                (std::abs(rope.savedShapeAPosition.x) > 0.1f || std::abs(rope.savedShapeAPosition.y) > 0.1f) &&
                                (std::abs(rope.savedShapeBPosition.x) > 0.1f || std::abs(rope.savedShapeBPosition.y) > 0.1f);

                            if (hasValidSavedPositions) {
                                shapes[rope.shapeA].position = rope.savedShapeAPosition;
                                shapes[rope.shapeA].rotation = rope.savedShapeARotation;
                                shapes[rope.shapeB].position = rope.savedShapeBPosition;
                                shapes[rope.shapeB].rotation = rope.savedShapeBRotation;
                            }

                            // Clean up any existing rope joint
                            if (rope.joint) {
                                physics.deleteRope(rope);
                            }
                        }

                        if (!physics.ispaused) {
                            for (auto& shape : shapes) {
                                // Create new physics body with reset position
                                physics.createPhysicsBody(shape);
                                if (shape.body) {
                                    // Apply saved Box2D state
                                    shape.body->SetTransform(shape.savedPosition, shape.savedAngle);
                                    shape.body->SetLinearVelocity(shape.savedLinearVelocity);
                                    shape.body->SetAngularVelocity(shape.savedAngularVelocity);
                                }
                            }

                            for (auto& rope : ropes) {
                                if (rope.shapeA >= 0 && rope.shapeA < (int)shapes.size() &&
                                    rope.shapeB >= 0 && rope.shapeB < (int)shapes.size()) {
                                    physics.createRope(rope, shapes);
                                }
                            }
                        }
                    }
                }
            

            // Simulate button
            // Simulate button
                if (ImGui::Button("SIMULATE")) {
                    for (auto& shape : shapes) {
                        if (!shape.body) {
                            physics.createPhysicsBody(shape);
                        }
                    }

                    // Create physics joints for ropes with preserved lengths
                    for (auto& rope : ropes) {
                        if (!rope.joint) {
                            // Ensure saved length is available
                            if (rope.maxLength <= 0.0f && rope.savedMaxLength > 0.0f) {
                                rope.maxLength = rope.savedMaxLength;
                            }
                            physics.createRope(rope, shapes);
                        }
                    }
                }


            if (customFont) ImGui::PopFont();
            ImGui::End();
        }

            physics.setGravity(gravity);

            physics.step(1.0f / 60.0f,shapes);
            physics.syncShapes(shapes);

        window.clear(sf::Color(30, 30, 30, 255));
        slidingPanel.draw(window);


        // Draw shapes
        for (int i = 0; i < (int)shapes.size(); ++i) {
            const Shape& s = shapes[i];

            // Highlight shape if it's being connected in joint mode
            bool isHighlighted = (currentTool == ToolType::Joint && ropeConnectionCount == 1 && i == firstConnectedShape);
            sf::Color shapeColor = i == selectedShapeIndex ? sf::Color(220, 220, 220) :
                isHighlighted ? sf::Color(100, 255, 100) : sf::Color(128, 128, 128);

            if (s.type == Shape::Rectangle) {
                sf::RectangleShape rect(sf::Vector2f(s.width, s.height));
                rect.setOrigin(s.width / 2.f, s.height / 2.f);
                rect.setPosition(s.position);
                rect.setRotation(s.rotation);
                rect.setFillColor(shapeColor);
                window.draw(rect);
            }
            else if (s.type == Shape::Circle) {
                sf::CircleShape circle(s.radius);
                circle.setOrigin(s.radius, s.radius);
                circle.setPosition(s.position);
                circle.setRotation(s.rotation);
                circle.setFillColor(shapeColor);
                window.draw(circle);
            }
            else if (s.type == Shape::Triangle) {
                float base = s.baseLength;

                // Convert angles to radians
                float angleA_rad = s.angleA * 3.1415926f / 180.f;
                float angleB_rad = s.angleB * 3.1415926f / 180.f;
                float angleC_rad = 3.1415926f - angleA_rad - angleB_rad;

                // Use Law of Sines to calculate other side
                float sideAB = base * std::sin(angleA_rad) / std::sin(angleC_rad);

                // Define triangle points in local space
                sf::Vector2f B(0.f, 0.f);
                sf::Vector2f C(base, 0.f);
                sf::Vector2f A(
                    sideAB * std::cos(angleB_rad),
                    -sideAB * std::sin(angleB_rad)
                );

                sf::Vector2f centroid = (A + B + C) / 3.f;
                A -= centroid;
                B -= centroid;
                C -= centroid;

                sf::ConvexShape triangle;
                triangle.setPointCount(3);
                triangle.setPoint(0, A);
                triangle.setPoint(1, B);
                triangle.setPoint(2, C);

                triangle.setPosition(s.position);
                triangle.setRotation(s.rotation);
                triangle.setFillColor(shapeColor);

                window.draw(triangle);
            }
        }

        // Draw ropes with enhanced visuals
        for (int i = 0; i < (int)ropes.size(); ++i) {
            const Rope& rope = ropes[i];
            if (rope.shapeA >= 0 && rope.shapeA < shapes.size() &&
                rope.shapeB >= 0 && rope.shapeB < shapes.size()) {

                sf::Vector2f posA = shapes[rope.shapeA].position;
                sf::Vector2f posB = shapes[rope.shapeB].position;

                // Draw rope line with custom color and thickness
                sf::Color ropeColor = rope.isEnabled ? rope.color : sf::Color(rope.color.r / 2, rope.color.g / 2, rope.color.b / 2);
                if (i == selectedRopeIndex) {
                    ropeColor = sf::Color::Red;
                }

                // For thicker lines, we'll draw multiple lines
                for (int t = 0; t < (int)rope.thickness; ++t) {
                    sf::Vertex line[] = {
                        sf::Vertex(sf::Vector2f(posA.x + t - rope.thickness / 2, posA.y), ropeColor),
                        sf::Vertex(sf::Vector2f(posB.x + t - rope.thickness / 2, posB.y), ropeColor)
                    };
                    window.draw(line, 2, sf::Lines);
                }

                // Draw connection points
                sf::CircleShape endpointA(4);
                endpointA.setOrigin(4, 4);
                endpointA.setPosition(posA);
                endpointA.setFillColor(ropeColor);
                window.draw(endpointA);

                sf::CircleShape endpointB(4);
                endpointB.setOrigin(4, 4);
                endpointB.setPosition(posB);
                endpointB.setFillColor(ropeColor);
                window.draw(endpointB);
            }
        }
        // Draw custom crosshair when in joint mode
        if (currentTool == ToolType::Joint) {  
            sf::Vector2f mousePos = window.mapPixelToCoords(sf::Mouse::getPosition(window));

            // Draw crosshair lines
            sf::RectangleShape horizontalLine(sf::Vector2f(20, 2));
            horizontalLine.setOrigin(10, 1);
            horizontalLine.setPosition(mousePos);
            horizontalLine.setFillColor(sf::Color::Red);
            window.draw(horizontalLine);

            sf::RectangleShape verticalLine(sf::Vector2f(2, 20));
            verticalLine.setOrigin(1, 10);
            verticalLine.setPosition(mousePos);
            verticalLine.setFillColor(sf::Color::Red);
            window.draw(verticalLine);
        }


        ImGui::SFML::Render(window);
        window.display();
    }


    ImGui::SFML::Shutdown();
    return 0;
}
