# 🧩 Physics Simulation Project

An interactive **2D Physics Simulator** built with **C++**, **SFML**, and **ImGui**.  
This project allows users to create, manipulate, and visualize physical objects such as rectangles, circles, and ropes in real-time with collision detection, dynamic interactions, and a custom UI panel.

---

## 🚀 Features

- **Real-time 2D Physics Engine** – Simulates motion, gravity, and collisions between objects.  
- **Custom Object Creation** – Create and manipulate shapes like rectangles, circles, and ropes directly on the canvas.  
- **Collision Listener System** – Modular system for detecting and handling collisions.  
- **Interactive User Interface** – Uses ImGui for control panels, shape tools, and simulation settings.  
- **Dark Mode Support** – Integrates Windows DWM API for modern UI styling.

---

## 📂 Project Structure
├── collisionlistener.cpp # Handles collision detection events
├── collisionlistener.hpp # Collision listener class definitions
├── main.cpp # Entry point of the simulator
├── physics.cpp # Core physics simulation logic
├── physics.hpp # Physics class definitions
├── shapes.hpp # Shape definitions (rectangle, circle, rope)
├── sidepanel.cpp # Implements ImGui-based side panel
├── sidepanel.hpp # Header for side panel UI
├── test_rigid_joint.cpp # Rigid joint and constraint testing
├── uidesign.hpp # Handles UI design and layout
├── imgui/ # ImGui library files
├── resources/ # Assets, textures, fonts
├── ConsoleApplication1.sln # Visual Studio solution
├── README.md # Project documentation


---

## Requirements

- **C++17 or later**
- **SFML (Simple and Fast Multimedia Library)**
- **ImGui-SFML binding**

### Example installation (macOS/Linux with Homebrew):
```bash
brew install sfml

##How It Works
Main Loop (main.cpp) – Initializes SFML and ImGui, manages rendering and input.
Physics Engine (physics.cpp) – Handles movement, gravity, and collisions.
UI System (sidepanel.cpp) – Creates interactive panels and sliders.
Rendering (sf::RenderWindow) – Draws all shapes and UI elements in real time.

## Build Instructions
Option 1: Using Visual Studio
Open ConsoleApplication1.sln.
Build solution (Ctrl + Shift + B).
Run the project.

Option 2: Using g++
g++ main.cpp physics.cpp sidepanel.cpp collisionlistener.cpp test_rigid_joint.cpp -o PhysicsSim -lsfml-graphics -lsfml-window -lsfml-system
./PhysicsSim

Controls
Action	Description
Left-click + Drag	Move an object
Right-click	Create new shape
Space	Pause / Resume simulation
Delete	Remove selected shape

Future Improvements

Add spring and soft-body mechanics
Implement shape rotation and constraints
Save and load simulation states
Expand UI features (object properties, presets)