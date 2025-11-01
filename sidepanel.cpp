#include "sidepanel.hpp"
#include <cmath>
#include"imgui-SFML.h"
#include<iostream>

sidepanel::sidepanel(float width, float height, float speed)
    : panelwidth(width), panelheight(height), panelspeed(speed), panelvisible(false) {


    if (!font.loadFromFile("resources/fonts/open.ttf")) {
        std::cerr << "Failed to load font from 'resources/fonts/open.ttf'" << std::endl;
        
    }
    
    panel.setSize(sf::Vector2f(panelwidth, panelheight));
    panel.setPosition(-panelwidth, 0); 
    panel.setFillColor(sf::Color(128, 128, 128));       
    panel.setOutlineThickness(6);
    panel.setOutlineColor(sf::Color(137, 148, 153));

    
    button.setSize(sf::Vector2f(70.f, 30.f));
    button.setFillColor(sf::Color(128, 128, 128));      
    button.setOutlineThickness(5);
    button.setOutlineColor(sf::Color(137, 148, 153));


    
    buttonText.setFont(font);
    buttonText.setString("MENU");
    buttonText.setCharacterSize(16);
    buttonText.setFillColor(sf::Color::White);
	buttonText.setPosition(button.getPosition().x + 10.f, button.getPosition().y + 5.f);
}


void sidepanel::buttonposition(float x, float y) {
    buttonx = x;
    buttony = y;
    button.setPosition(panel.getPosition().x + panelwidth + buttonx, buttony);
}

void sidepanel::toggle() {
    panelvisible = !panelvisible;
}

void sidepanel::update(float deltatime) {
    float targetx = panelvisible ? 0.f : -panelwidth;
    float currentx = panel.getPosition().x;
    float direction = (targetx > currentx) ? 1.f : -1.f;

    if (std::abs(currentx - targetx) > 1.f) {
        float move = direction * panelspeed * deltatime;
        if (std::abs(move) > std::abs(targetx - currentx)) {
            move = targetx - currentx;
        }
        panel.move(move, 0);
        button.setPosition(panel.getPosition().x + panelwidth + buttonx + 20.f, buttony + 10.f);
        buttonText.setPosition(button.getPosition().x + 10.f, button.getPosition().y + 5.f);
    }
    else {
        panel.setPosition(targetx, 0);
        button.setPosition(targetx + panelwidth + buttonx + 20.f, buttony + 10.f);
        buttonText.setPosition(button.getPosition().x + 10.f, button.getPosition().y + 5.f);
    }
}

void sidepanel::draw(sf::RenderWindow& window) {
    window.draw(panel);
    window.draw(button);
	window.draw(buttonText);
}

bool sidepanel::isButtonClicked(const sf::Vector2f& mousePos) {
    return button.getGlobalBounds().contains(mousePos);
}

bool sidepanel::isSliding() const {
    float x = panel.getPosition().x;
    return (x != 0.f && x != -panelwidth);
}

bool sidepanel::isVisible() const {
    return panelvisible;
}


float sidepanel::getWidth() const {
    return panelwidth;
}
float sidepanel::getposition()const {
	return panel.getPosition().x;
}

