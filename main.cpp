#include <SFML/Audio.hpp>
#include <SFML/Graphics.hpp>

#include <algorithm>
#include <cmath>
#include <random>
#include <string>
#include <vector>

namespace
{
    constexpr float kWindowWidth = 800.f;
    constexpr float kWindowHeight = 600.f;
    constexpr float kPaddleWidth = 12.f;
    constexpr float kPaddleHeight = 110.f;
    constexpr float kBallRadius = 8.f;
    constexpr float kPaddleSpeed = 420.f;
    constexpr float kAiSpeed = 360.f;
    constexpr float kInitialBallSpeed = 320.f;
    constexpr float kMaxBallSpeed = 720.f;
    constexpr float kSpeedIncreasePerHit = 18.f;
    constexpr float kMinVerticalSpeed = 95.f;
    constexpr float kPi = 3.14159265f;
    constexpr float kMaxBounceAngle = 70.f * kPi / 180.f;
    constexpr int kWinningScore = 5;

    float randomFloat(float min, float max)
    {
        static std::mt19937 rng(std::random_device{}());
        std::uniform_real_distribution<float> dist(min, max);
        return dist(rng);
    }

    void clampPaddle(sf::RectangleShape &paddle)
    {
        sf::Vector2f position = paddle.getPosition();
        position.y = std::clamp(position.y, 0.f, kWindowHeight - paddle.getSize().y);
        paddle.setPosition(position);
    }

    void centerText(sf::Text &text, sf::Vector2f position)
    {
        const sf::FloatRect bounds = text.getLocalBounds();
        text.setOrigin({bounds.position.x + bounds.size.x / 2.f,
                        bounds.position.y + bounds.size.y / 2.f});
        text.setPosition(position);
    }

    void resetBall(sf::CircleShape &ball, sf::Vector2f &velocity, float direction)
    {
        ball.setPosition({kWindowWidth / 2.f, kWindowHeight / 2.f});

        const float angle = randomFloat(-0.65f, 0.65f);
        velocity.x = direction * kInitialBallSpeed * std::cos(angle);
        velocity.y = kInitialBallSpeed * std::sin(angle);

        // Prevent boring straight horizontal movement after each serve.
        if (std::abs(velocity.y) < 110.f)
        {
            velocity.y = (randomFloat(0.f, 1.f) < 0.5f ? -1.f : 1.f) * 110.f;
        }
    }

    void updateAiPaddle(sf::RectangleShape &paddle, const sf::CircleShape &ball, float dt)
    {
        const float paddleCenter = paddle.getPosition().y + paddle.getSize().y / 2.f;
        const float deadZone = 14.f;

        if (ball.getPosition().y < paddleCenter - deadZone)
        {
            paddle.move({0.f, -kAiSpeed * dt});
        }
        else if (ball.getPosition().y > paddleCenter + deadZone)
        {
            paddle.move({0.f, kAiSpeed * dt});
        }

        clampPaddle(paddle);
    }

    bool handlePaddleCollision(sf::CircleShape &ball,
                               sf::Vector2f &velocity,
                               const sf::RectangleShape &paddle,
                               bool hitLeftPaddle)
    {
        const auto ballBounds = ball.getGlobalBounds();
        const auto paddleBounds = paddle.getGlobalBounds();

        if (!ballBounds.findIntersection(paddleBounds))
        {
            return false;
        }

        // Only bounce if the ball is actually travelling into the paddle.
        if (hitLeftPaddle && velocity.x >= 0.f)
        {
            return false;
        }

        if (!hitLeftPaddle && velocity.x <= 0.f)
        {
            return false;
        }

        const float paddleCenterY = paddle.getPosition().y + paddle.getSize().y / 2.f;
        const float relativeIntersectY = ball.getPosition().y - paddleCenterY;
        const float normalizedImpact = std::clamp(relativeIntersectY / (paddle.getSize().y / 2.f), -1.f, 1.f);

        const float currentSpeed = std::sqrt(velocity.x * velocity.x + velocity.y * velocity.y);
        const float newSpeed = std::min(currentSpeed + kSpeedIncreasePerHit, kMaxBallSpeed);
        const float bounceAngle = normalizedImpact * kMaxBounceAngle;
        const float horizontalDirection = hitLeftPaddle ? 1.f : -1.f;

        velocity.x = horizontalDirection * newSpeed * std::cos(bounceAngle);
        velocity.y = newSpeed * std::sin(bounceAngle);

        // Keep the game from falling into repetitive near-horizontal loops.
        if (std::abs(velocity.y) < kMinVerticalSpeed)
        {
            const float fallbackDirection = (normalizedImpact == 0.f)
                                                ? (randomFloat(0.f, 1.f) < 0.5f ? -1.f : 1.f)
                                                : (normalizedImpact < 0.f ? -1.f : 1.f);
            velocity.y = fallbackDirection * kMinVerticalSpeed;
        }

        // Push the ball outside the paddle so it never sticks.
        sf::Vector2f correctedPosition = ball.getPosition();
        if (hitLeftPaddle)
        {
            correctedPosition.x = paddle.getPosition().x + paddle.getSize().x + kBallRadius + 0.5f;
        }
        else
        {
            correctedPosition.x = paddle.getPosition().x - kBallRadius - 0.5f;
        }
        ball.setPosition(correctedPosition);

        return true;
    }
} // namespace

int main()
{
    sf::RenderWindow window(sf::VideoMode({static_cast<unsigned int>(kWindowWidth),
                                           static_cast<unsigned int>(kWindowHeight)}),
                            "Pong Game - SFML 3");
    window.setFramerateLimit(120);

    // ===== GAME OBJECTS =====
    sf::RectangleShape leftPaddle({kPaddleWidth, kPaddleHeight});
    sf::RectangleShape rightPaddle({kPaddleWidth, kPaddleHeight});
    sf::CircleShape ball(kBallRadius);

    leftPaddle.setFillColor(sf::Color::White);
    rightPaddle.setFillColor(sf::Color::White);
    ball.setFillColor(sf::Color::White);

    leftPaddle.setPosition({30.f, (kWindowHeight - kPaddleHeight) / 2.f});
    rightPaddle.setPosition({kWindowWidth - 30.f - kPaddleWidth, (kWindowHeight - kPaddleHeight) / 2.f});

    // Make the ball position represent its center. This simplifies collisions.
    ball.setOrigin({kBallRadius, kBallRadius});

    sf::Vector2f ballVelocity;
    resetBall(ball, ballVelocity, randomFloat(0.f, 1.f) < 0.5f ? -1.f : 1.f);

    // ===== GAME STATE =====
    int scoreLeft = 0;
    int scoreRight = 0;
    bool gameOver = false;
    bool aiEnabled = false;

    // ===== UI =====
    sf::Font font;
    const bool fontLoaded = font.openFromFile("ARIAL.TTF");

    sf::Text scoreText(font, "", 32);
    sf::Text messageText(font, "", 28);
    sf::Text helperText(font, "", 18);

    if (fontLoaded)
    {
        scoreText.setFillColor(sf::Color::White);
        messageText.setFillColor(sf::Color::White);
        helperText.setFillColor(sf::Color(190, 190, 190));
    }

    // ===== OPTIONAL SOUND HOOKS =====
    sf::SoundBuffer paddleBuffer;
    sf::SoundBuffer scoreBuffer;
    sf::Sound paddleSound(paddleBuffer);
    sf::Sound scoreSound(scoreBuffer);

    const bool paddleSoundLoaded = paddleBuffer.loadFromFile("hit.wav");
    const bool scoreSoundLoaded = scoreBuffer.loadFromFile("jump.wav");

    std::vector<sf::RectangleShape> centerLine;
    for (float y = 0.f; y < kWindowHeight; y += 24.f)
    {
        sf::RectangleShape dash({4.f, 14.f});
        dash.setFillColor(sf::Color(90, 90, 90));
        dash.setPosition({kWindowWidth / 2.f - 2.f, y + 4.f});
        centerLine.push_back(dash);
    }

    sf::Clock frameClock;

    while (window.isOpen())
    {
        const float dt = std::min(frameClock.restart().asSeconds(), 0.02f);

        // ===== EVENTS =====
        while (const auto event = window.pollEvent())
        {
            if (event->is<sf::Event::Closed>())
            {
                window.close();
            }

            if (const auto *key = event->getIf<sf::Event::KeyPressed>())
            {
                if (key->code == sf::Keyboard::Key::Escape)
                {
                    window.close();
                }

                if (key->code == sf::Keyboard::Key::A)
                {
                    aiEnabled = !aiEnabled;
                }

                if (key->code == sf::Keyboard::Key::Enter && gameOver)
                {
                    scoreLeft = 0;
                    scoreRight = 0;
                    gameOver = false;

                    leftPaddle.setPosition({30.f, (kWindowHeight - kPaddleHeight) / 2.f});
                    rightPaddle.setPosition({kWindowWidth - 30.f - kPaddleWidth, (kWindowHeight - kPaddleHeight) / 2.f});
                    resetBall(ball, ballVelocity, randomFloat(0.f, 1.f) < 0.5f ? -1.f : 1.f);
                }
            }
        }

        if (!gameOver)
        {
            // ===== LEFT PADDLE (PLAYER) =====
            float leftMovement = 0.f;
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::W))
            {
                leftMovement -= kPaddleSpeed * dt;
            }
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::S))
            {
                leftMovement += kPaddleSpeed * dt;
            }
            leftPaddle.move({0.f, leftMovement});
            clampPaddle(leftPaddle);

            // ===== RIGHT PADDLE (PLAYER OR AI) =====
            if (aiEnabled)
            {
                updateAiPaddle(rightPaddle, ball, dt);
            }
            else
            {
                float rightMovement = 0.f;
                if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Up))
                {
                    rightMovement -= kPaddleSpeed * dt;
                }
                if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Down))
                {
                    rightMovement += kPaddleSpeed * dt;
                }
                rightPaddle.move({0.f, rightMovement});
                clampPaddle(rightPaddle);
            }

            // ===== BALL UPDATE =====
            ball.move({ballVelocity.x * dt, ballVelocity.y * dt});

            // Top and bottom wall collision.
            if (ball.getPosition().y - kBallRadius <= 0.f)
            {
                ball.setPosition({ball.getPosition().x, kBallRadius});
                ballVelocity.y = std::abs(ballVelocity.y);
            }
            else if (ball.getPosition().y + kBallRadius >= kWindowHeight)
            {
                ball.setPosition({ball.getPosition().x, kWindowHeight - kBallRadius});
                ballVelocity.y = -std::abs(ballVelocity.y);
            }

            const bool hitPaddle = handlePaddleCollision(ball, ballVelocity, leftPaddle, true) ||
                                   handlePaddleCollision(ball, ballVelocity, rightPaddle, false);

            if (hitPaddle && paddleSoundLoaded)
            {
                paddleSound.play();
            }

            // ===== SCORING =====
            if (ball.getPosition().x + kBallRadius < 0.f)
            {
                ++scoreRight;
                if (scoreSoundLoaded)
                {
                    scoreSound.play();
                }

                gameOver = (scoreRight >= kWinningScore);
                resetBall(ball, ballVelocity, -1.f);
            }
            else if (ball.getPosition().x - kBallRadius > kWindowWidth)
            {
                ++scoreLeft;
                if (scoreSoundLoaded)
                {
                    scoreSound.play();
                }

                gameOver = (scoreLeft >= kWinningScore);
                resetBall(ball, ballVelocity, 1.f);
            }
        }

        // ===== DRAW =====
        window.clear(sf::Color(18, 18, 18));

        // Prebuilt center line for a cleaner look.
        for (const auto &dash : centerLine)
        {
            window.draw(dash);
        }

        window.draw(leftPaddle);
        window.draw(rightPaddle);
        window.draw(ball);

        if (fontLoaded)
        {
            scoreText.setString(std::to_string(scoreLeft) + "   :   " + std::to_string(scoreRight));
            centerText(scoreText, {kWindowWidth / 2.f, 30.f});
            window.draw(scoreText);

            helperText.setString(aiEnabled ? "AI: ON  (press A to toggle)" : "AI: OFF  |  Right paddle: Up / Down  |  press A to toggle");
            centerText(helperText, {kWindowWidth / 2.f, kWindowHeight - 18.f});
            window.draw(helperText);

            if (gameOver)
            {
                std::string winnerText = (scoreLeft > scoreRight)
                                             ? "Left Player Wins!"
                                             : (aiEnabled ? "AI Wins!" : "Right Player Wins!");

                messageText.setString(winnerText + "\nPress Enter to restart");
                centerText(messageText, {kWindowWidth / 2.f, kWindowHeight / 2.f});
                window.draw(messageText);
            }
        }

        window.display();
    }

    return 0;
}