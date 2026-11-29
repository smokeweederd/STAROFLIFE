#pragma once
#include "StarCommon.h"
#include "StarLookAndFeel.h"
#include "PluginProcessor.h"

class TetrisComponent : public juce::Component,
                        private juce::Timer
{
public:
    explicit TetrisComponent(bool musicFound)
        : hasMusic(musicFound)
    {
        pieceColors[0] = juce::Colour(0xff6fe3ff);
        pieceColors[1] = juce::Colour(0xff5c7cff);
        pieceColors[2] = juce::Colour(0xffffb45c);
        pieceColors[3] = juce::Colour(0xfff4f7ff);
        pieceColors[4] = juce::Colour(0xff7ef0b0);
        pieceColors[5] = juce::Colour(0xffc77dff);
        pieceColors[6] = juce::Colour(0xffff7d9c);

        setWantsKeyboardFocus(true);
        reset();
        startTimerHz(60);
    }

    ~TetrisComponent() override { stopTimer(); }

    void visibilityChanged() override
    {
        if (isVisible())
            grabKeyboardFocus();
    }

    void paint(juce::Graphics& g) override
    {
        juce::ColourGradient sky(
            juce::Colour(0xff0b1a3a), 0, 0,
            juce::Colour(0xff9fc9ef), 0,
            (float) getHeight(), false);
        g.setGradientFill(sky);
        g.fillAll();

        g.setColour(juce::Colour(0xfff0f7ff));
        g.fillEllipse(-60, (float) getHeight() - 46, 260, 70);
        g.fillEllipse(150, (float) getHeight() - 52, 320, 80);

        g.setColour(juce::Colours::white);
        for (auto& s : snow)
            g.fillEllipse(s.x - s.r, s.y - s.r, s.r * 2.0f, s.r * 2.0f);

        auto board = getBoardRect();

        g.setColour(juce::Colour(0xffe8f4ff).withAlpha(0.85f));
        g.fillRoundedRectangle(board, 8);
        g.setColour(juce::Colour(0xff2b5f9e));
        g.drawRoundedRectangle(board, 8, 3);

        for (int r = 0; r < rows; ++r)
            for (int c = 0; c < cols; ++c)
                if (grid[r][c] >= 0)
                    drawCell(g, r, c, pieceColors[grid[r][c]]);

        if (!gameOver)
            for (auto& q : cellsFor(curPiece, curRot))
            {
                int r = curY + q.y, c = curX + q.x;
                if (r >= 0 && r < rows && c >= 0 && c < cols)
                    drawCell(g, r, c, pieceColors[curPiece]);
            }

        auto panel = juce::Rectangle<float>(
            board.getRight() + 14, board.getY(), 130, board.getHeight());

        g.setColour(juce::Colour(0xff12315e).withAlpha(0.75f));
        g.fillRoundedRectangle(panel, 10);

        g.setColour(juce::Colours::white);
        g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
        g.drawText("SCORE", (int) panel.getX(), (int) panel.getY() + 12,
            (int) panel.getWidth(), 22, juce::Justification::centred);
        g.setFont(juce::Font(juce::FontOptions(20.0f, juce::Font::bold)));
        g.drawText(juce::String(score), (int) panel.getX(),
            (int) panel.getY() + 34, (int) panel.getWidth(), 28,
            juce::Justification::centred);
        g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
        g.drawText("LINES", (int) panel.getX(), (int) panel.getY() + 78,
            (int) panel.getWidth(), 22, juce::Justification::centred);
        g.setFont(juce::Font(juce::FontOptions(20.0f, juce::Font::bold)));
        g.drawText(juce::String(linesCleared), (int) panel.getX(),
            (int) panel.getY() + 100, (int) panel.getWidth(), 28,
            juce::Justification::centred);

        if (!hasMusic)
        {
            g.setColour(juce::Colour(0xffff7d9c));
            g.setFont(juce::Font(juce::FontOptions(11.0f)));
            g.drawFittedText("NO MUSIC FOUND:\nput an mp3 into the\nMedia folder",
                (int) panel.getX(), (int) panel.getBottom() - 80,
                (int) panel.getWidth(), 70,
                juce::Justification::centred, 3);
        }

        if (gameOver)
        {
            g.setColour(juce::Colour(0xcc0b1a3a));
            g.fillRoundedRectangle(board, 8);
            g.setColour(juce::Colours::white);
            g.setFont(juce::Font(juce::FontOptions(24.0f, juce::Font::bold)));
            g.drawText("GAME OVER", (int) board.getX(),
                (int) board.getCentreY() - 40, (int) board.getWidth(), 40,
                juce::Justification::centred);
            g.setFont(juce::Font(juce::FontOptions(13.0f)));
            g.drawText("ENTER = RESTART", (int) board.getX(),
                (int) board.getCentreY() + 10, (int) board.getWidth(), 26,
                juce::Justification::centred);
        }
    }

    bool keyPressed(const juce::KeyPress& key) override
    {
        if (gameOver)
        {
            if (key.isKeyCode(juce::KeyPress::returnKey))
            {
                reset();
                grabKeyboardFocus();
            }
            return true;
        }

        if (key.isKeyCode(juce::KeyPress::leftKey))
            tryMove(-1, 0);
        else if (key.isKeyCode(juce::KeyPress::rightKey))
            tryMove(1, 0);
        else if (key.isKeyCode(juce::KeyPress::upKey))
            rotate();
        else if (key.isKeyCode(juce::KeyPress::downKey))
        {
            if (tryMove(0, 1))
                score += 1;
        }
        else if (key.isKeyCode(juce::KeyPress::spaceKey))
            hardDrop();
        else
            return false;

        repaint();
        return true;
    }

private:
    static constexpr int rows = 20;
    static constexpr int cols = 10;
    static constexpr int cellSize = 22;

    static constexpr int pieceSizes[7] = { 4, 3, 3, 2, 3, 3, 3 };

    static constexpr int pieceMats[7][16] =
    {
        { 0,0,0,0, 1,1,1,1, 0,0,0,0, 0,0,0,0 },   // I
        { 1,0,0,0, 1,1,1,0, 0,0,0,0, 0,0,0,0 },   // J
        { 0,0,1,0, 1,1,1,0, 0,0,0,0, 0,0,0,0 },   // L
        { 1,1,0,0, 1,1,0,0, 0,0,0,0, 0,0,0,0 },   // O
        { 0,1,1,0, 1,1,0,0, 0,0,0,0, 0,0,0,0 },   // S
        { 0,1,0,0, 1,1,1,0, 0,0,0,0, 0,0,0,0 },   // T
        { 1,1,0,0, 0,1,1,0, 0,0,0,0, 0,0,0,0 }    // Z
    };

    struct Snowflake { float x, y, r, speed, drift; };
    std::vector<Snowflake> snow;

    juce::Colour pieceColors[7];

    int grid[rows][cols];
    int curPiece = 0, curRot = 0, curX = 0, curY = 0;
    int score = 0, linesCleared = 0;
    float fallTime = 0.0f;
    bool gameOver = false, hasMusic = false;

    static std::vector<juce::Point<int>> cellsFor(int piece, int rot)
    {
        int n = pieceSizes[piece];
        std::vector<juce::Point<int>> out;

        for (int r = 0; r < n; ++r)
            for (int c = 0; c < n; ++c)
            {
                int sr = r, sc = c;
                for (int t = 0; t < rot; ++t)
                {
                    int nr = sc, nc = n - 1 - sr;
                    sr = nr; sc = nc;
                }
                if (pieceMats[piece][sr * n + sc])
                    out.push_back({ sc, sr });
            }
        return out;
    }

    bool collide(int piece, int px, int py, int rot) const
    {
        for (auto& q : cellsFor(piece, rot))
        {
            int r = py + q.y, c = px + q.x;
            if (c < 0 || c >= cols || r >= rows) return true;
            if (r >= 0 && grid[r][c] >= 0) return true;
        }
        return false;
    }

    bool canMove(int dx, int dy) const
    {
        return !collide(curPiece, curX + dx, curY + dy, curRot);
    }

    bool tryMove(int dx, int dy)
    {
        if (!canMove(dx, dy))
            return false;
        curX += dx;
        curY += dy;
        return true;
    }

    void rotate()
    {
        if (curPiece == 3)
            return;

        int nr = (curRot + 1) % 4;

        for (int dx : { 0, -1, 1, -2, 2 })
            if (!collide(curPiece, curX + dx, curY, nr))
            {
                curX += dx;
                curRot = nr;
                return;
            }
    }

    void hardDrop()
    {
        while (canMove(0, 1))
        {
            ++curY;
            score += 2;
        }
        lockPiece();
    }

    void lockPiece()
    {
        bool above = false;

        for (auto& q : cellsFor(curPiece, curRot))
        {
            int r = curY + q.y, c = curX + q.x;
            if (r < 0)
            {
                above = true;
                continue;
            }
            grid[r][c] = curPiece;
        }

        if (above)
        {
            gameOver = true;
            return;
        }

        clearLines();
        score += 10;
        spawn();
    }

    void clearLines()
    {
        int cleared = 0;

        for (int r = rows - 1; r >= 0; --r)
        {
            bool full = true;
            for (int c = 0; c < cols; ++c)
                if (grid[r][c] < 0) { full = false; break; }

            if (full)
            {
                ++cleared;
                for (int rr = r; rr > 0; --rr)
                    for (int c = 0; c < cols; ++c)
                        grid[rr][c] = grid[rr - 1][c];
                for (int c = 0; c < cols; ++c)
                    grid[0][c] = -1;
                ++r;
            }
        }

        if (cleared > 0)
        {
            linesCleared += cleared;
            score += 100 * cleared * cleared;
        }
    }

    void spawn()
    {
        curPiece = juce::Random::getSystemRandom().nextInt(7);
        curRot = 0;

        int n = pieceSizes[curPiece];
        curX = (cols - n) / 2;
        curY = -1;

        if (collide(curPiece, curX, curY, curRot))
            gameOver = true;
    }

    float fallInterval() const
    {
        int level = linesCleared / 5;
        return juce::jmax(0.12f, 0.8f - 0.06f * (float) level);
    }

    juce::Rectangle<float> getBoardRect() const
    {
        return juce::Rectangle<float>(18.0f, 30.0f,
            (float) (cols * cellSize), (float) (rows * cellSize));
    }

    void drawCell(juce::Graphics& g, int r, int c, juce::Colour col)
    {
        auto board = getBoardRect();
        float x = board.getX() + c * cellSize;
        float y = board.getY() + r * cellSize;

        g.setColour(col);
        g.fillRoundedRectangle(x + 1, y + 1,
            (float) cellSize - 2, (float) cellSize - 2, 4);

        g.setColour(juce::Colours::white.withAlpha(0.25f));
        g.drawRoundedRectangle(x + 1, y + 1,
            (float) cellSize - 2, (float) cellSize - 2, 4, 1);
    }

    void reset()
    {
        for (int r = 0; r < rows; ++r)
            for (int c = 0; c < cols; ++c)
                grid[r][c] = -1;

        score = 0;
        linesCleared = 0;
        fallTime = 0.0f;
        gameOver = false;

        spawn();
        initSnow();
    }

    void initSnow()
    {
        snow.clear();
        auto& rnd = juce::Random::getSystemRandom();

        for (int i = 0; i < 70; ++i)
            snow.push_back({
                rnd.nextFloat() * 420.0f,
                rnd.nextFloat() * 560.0f,
                1.5f + rnd.nextFloat() * 2.5f,
                20.0f + rnd.nextFloat() * 40.0f,
                (rnd.nextFloat() - 0.5f) * 12.0f });
    }

    void updateSnow()
    {
        auto& rnd = juce::Random::getSystemRandom();

        for (auto& s : snow)
        {
            s.y += s.speed / 60.0f;
            s.x += s.drift / 60.0f;

            if (s.y > getHeight() + 5.0f)
            {
                s.y = -5.0f;
                s.x = rnd.nextFloat() * (float) getWidth();
            }
        }
    }

    void timerCallback() override
    {
        if (!gameOver)
        {
            fallTime += 1.0f / 60.0f;

            if (fallTime >= fallInterval())
            {
                fallTime = 0.0f;

                if (!tryMove(0, 1))
                    lockPiece();
            }
        }

        updateSnow();
        repaint();
    }
};

// ================= TETRIS WINDOW =================
class TetrisWindow : public juce::DialogWindow
{
public:
    explicit TetrisWindow(STAROFLIFEProcessor& p)
        : DialogWindow("TETRIS", juce::Colour(0xff0b1a3a), true)
    {
        setResizable(false, false);
        setContentOwned(
            new TetrisComponent(p.hasGameMusic()), true);

        setUsingNativeTitleBar(true);
        centreWithSize(420, 560);
        setVisible(true);
        toFront(true);
    }

    void closeButtonPressed() override
    {
        if (onClosed)
            juce::MessageManager::callAsync(onClosed);

        setVisible(false);
    }

    std::function<void()> onClosed;
};
