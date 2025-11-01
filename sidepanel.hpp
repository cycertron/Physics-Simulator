
#pragma once
#include <SFML/Graphics.hpp>

class sidepanel {
public:
    sidepanel(float width, float height, float speed = 400.f);

    void buttonposition(float x, float y);
    void toggle();
    void update(float deltatime);
    void draw(sf::RenderWindow& window);
    bool isButtonClicked(const sf::Vector2f& mousePos);
    bool isSliding() const;
    bool isVisible() const;
    float getWidth() const;
    float getposition()const;



private:
    sf::RectangleShape panel;
    sf::RectangleShape button;
    float panelwidth, panelheight, panelspeed;
    float buttonx = 0.f, buttony = 0.f;
    bool panelvisible = false;
	sf::Font font;
	sf::Text buttonText;
	
};
