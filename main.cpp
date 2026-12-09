#include <GL/freeglut.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

// ============================================================
// GEOMETRIC TRANSFORMATION VISUALIZER - ENHANCED EDITION
//
// Original features:
// 1. Triangle, rectangle and pentagon
// 2. Translation, rotation and scaling
// 3. X-axis and Y-axis reflection
// 4. X-shear and Y-shear
//
// Added features:
// 5. Animation
// 6. Reflection across an arbitrary line
// 7. Custom pivot point
// 8. Multiple color themes
// 9. Vertex coordinate labels
// 10. Undo and redo
// 11. Redesigned user interface
// ============================================================

// ================= WINDOW SETTINGS =================

const int WIDTH = 1200;
const int HEIGHT = 800;

const float PI = 3.14159265358979323846f;
const int HISTORY_LIMIT = 100;

// ================= DATA STRUCTURES =================

struct Point {
    float x = 0.0f;
    float y = 0.0f;
};

struct Transform {
    float tx = 0.0f;
    float ty = 0.0f;

    float sx = 1.0f;
    float sy = 1.0f;

    float angle = 0.0f;

    float shx = 0.0f;
    float shy = 0.0f;

    bool reflectX = false;
    bool reflectY = false;

    bool reflectLine = false;
    float lineAngle = 45.0f;
};

struct Color {
    float r, g, b;
};

struct Snapshot {
    Transform transform;
    Point pivot;
    bool customPivot;
    int colorTheme;
    int shape;
};

// ================= GLOBAL VARIABLES =================

Transform T;

vector<Point> originalShape;

int selectedShape = 1;
string shapeName = "Triangle";

Point customPivot = {0.0f, 0.0f};

bool useCustomPivot = false;
bool showVertices = true;
bool animationOn = false;
bool pivotEditMode = false;

int colorTheme = 0;

float animationSpeed = 45.0f;

vector<Snapshot> undoStack;
vector<Snapshot> redoStack;

// ================= COLOR THEMES =================

const Color originalColors[] = {
    {0.18f, 0.58f, 0.88f},
    {0.10f, 0.72f, 0.66f},
    {0.58f, 0.38f, 0.88f},
    {0.92f, 0.48f, 0.22f},
    {0.86f, 0.34f, 0.48f}
};

const Color transformedColors[] = {
    {0.20f, 0.78f, 0.48f},
    {0.95f, 0.62f, 0.18f},
    {0.20f, 0.68f, 0.88f},
    {0.82f, 0.38f, 0.72f},
    {0.62f, 0.76f, 0.24f}
};

// ================= BASIC DRAWING FUNCTIONS =================

void setColor(float r, float g, float b) {
    glColor3f(r, g, b);
}

void drawText(float x, float y, const string& value,
              void* font = GLUT_BITMAP_HELVETICA_12) {

    glRasterPos2f(x, y);

    for (unsigned char c : value) {
        glutBitmapCharacter(font, c);
    }
}

void drawCenteredText(float x, float y, const string& value,
                      void* font = GLUT_BITMAP_HELVETICA_18) {

    int width = glutBitmapLength(
        font,
        reinterpret_cast<const unsigned char*>(value.c_str())
    );

    drawText(x - width / 2.0f, y, value, font);
}

void fillRect(float x, float y, float w, float h, Color c) {

    setColor(c.r, c.g, c.b);

    glBegin(GL_QUADS);

    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);

    glEnd();
}

void outlineRect(float x, float y, float w, float h,
                 Color c, float lineWidth = 1.0f) {

    setColor(c.r, c.g, c.b);

    glLineWidth(lineWidth);

    glBegin(GL_LINE_LOOP);

    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);

    glEnd();
}

void drawLine(Point a, Point b, Color c, float width = 1.0f) {

    setColor(c.r, c.g, c.b);

    glLineWidth(width);

    glBegin(GL_LINES);

    glVertex2f(a.x, a.y);
    glVertex2f(b.x, b.y);

    glEnd();
}

Point add(Point a, Point b) {
    return {a.x + b.x, a.y + b.y};
}

Point subtract(Point a, Point b) {
    return {a.x - b.x, a.y - b.y};
}

// ================= SHAPE CREATION =================

void createShape(int choice) {

    originalShape.clear();

    selectedShape = choice;

    if (choice == 1) {

        shapeName = "Triangle";

        originalShape = {
            {-80, -60},
            {80, -60},
            {0, 80}
        };

    }
    else if (choice == 2) {

        shapeName = "Rectangle";

        originalShape = {
            {-80, -55},
            {80, -55},
            {80, 55},
            {-80, 55}
        };

    }
    else if (choice == 3) {

        shapeName = "Pentagon";

        originalShape = {
            {0, 90},
            {85, 28},
            {53, -75},
            {-53, -75},
            {-85, 28}
        };
    }
}

// ================= CENTROID =================

Point getCentroid() {

    Point center;

    if (originalShape.empty()) {
        return center;
    }

    for (Point p : originalShape) {

        center.x += p.x;
        center.y += p.y;
    }

    center.x /= static_cast<float>(originalShape.size());
    center.y /= static_cast<float>(originalShape.size());

    return center;
}

Point getActivePivot() {

    if (useCustomPivot) {
        return customPivot;
    }

    return getCentroid();
}

// ================= ARBITRARY LINE REFLECTION =================

// Reflect a point across a line passing through the pivot.
// lineAngle is measured counter-clockwise from the X-axis.

Point reflectAcrossLine(Point p, Point pivot, float lineAngle) {

    float angle = lineAngle * PI / 180.0f;

    float ux = cos(angle);
    float uy = sin(angle);

    Point v = subtract(p, pivot);

    float projection = v.x * ux + v.y * uy;

    Point projected = {
        projection * ux,
        projection * uy
    };

    Point reflected = {
        2.0f * projected.x - v.x,
        2.0f * projected.y - v.y
    };

    return add(pivot, reflected);
}

// ================= TRANSFORMATION ENGINE =================

Point transformPoint(Point p) {

    Point pivot = getActivePivot();

    Point v = subtract(p, pivot);

    float newX, newY;

    // 1. Reflection about X-axis

    if (T.reflectX) {
        v.y = -v.y;
    }

    // 2. Reflection about Y-axis

    if (T.reflectY) {
        v.x = -v.x;
    }

    // 3. Reflection about arbitrary line

    if (T.reflectLine) {

        Point reflected = reflectAcrossLine(
            add(pivot, v),
            pivot,
            T.lineAngle
        );

        v = subtract(reflected, pivot);
    }

    // 4. Shearing

    newX = v.x + T.shx * v.y;
    newY = v.y + T.shy * v.x;

    v.x = newX;
    v.y = newY;

    // 5. Scaling

    v.x *= T.sx;
    v.y *= T.sy;

    // 6. Rotation

    float rad = T.angle * PI / 180.0f;

    newX = v.x * cos(rad) - v.y * sin(rad);
    newY = v.x * sin(rad) + v.y * cos(rad);

    v.x = newX;
    v.y = newY;

    // 7. Restore pivot and apply translation

    return {
        pivot.x + v.x + T.tx,
        pivot.y + v.y + T.ty
    };
}

vector<Point> getTransformedShape() {

    vector<Point> result;

    for (Point p : originalShape) {
        result.push_back(transformPoint(p));
    }

    return result;
}

// ================= POLYGON DRAWING =================

void drawPolygon(const vector<Point>& points,
                 Color fill,
                 Color edge,
                 bool filled = true) {

    if (points.empty()) {
        return;
    }

    if (filled) {

        setColor(fill.r, fill.g, fill.b);

        glBegin(GL_POLYGON);

        for (Point p : points) {
            glVertex2f(p.x, p.y);
        }

        glEnd();
    }

    setColor(edge.r, edge.g, edge.b);

    glLineWidth(2.5f);

    glBegin(GL_LINE_LOOP);

    for (Point p : points) {
        glVertex2f(p.x, p.y);
    }

    glEnd();
}

// ================= VERTEX COORDINATES =================

void drawVertexMarkers(const vector<Point>& points,
                       Color c,
                       bool labels) {

    for (size_t i = 0; i < points.size(); ++i) {

        Point p = points[i];

        setColor(c.r, c.g, c.b);

        glPointSize(8.0f);

        glBegin(GL_POINTS);

        glVertex2f(p.x, p.y);

        glEnd();

        if (labels) {

            ostringstream label;

            label << "V" << (i + 1)
                  << " ("
                  << fixed << setprecision(0)
                  << p.x << ","
                  << p.y << ")";

            drawText(p.x + 8, p.y + 8, label.str());
        }
    }
}

// ================= PIVOT MARKER =================

void drawPivotMarker(Point p) {

    Color yellow = {0.98f, 0.72f, 0.12f};

    setColor(yellow.r, yellow.g, yellow.b);

    glLineWidth(2.0f);

    glBegin(GL_LINES);

    glVertex2f(p.x - 12, p.y);
    glVertex2f(p.x + 12, p.y);

    glVertex2f(p.x, p.y - 12);
    glVertex2f(p.x, p.y + 12);

    glEnd();

    drawText(
        p.x + 12,
        p.y + 10,
        useCustomPivot ? "Custom pivot" : "Centroid"
    );
}

// ================= ARBITRARY REFLECTION LINE =================

void drawArbitraryReflectionLine() {

    if (!T.reflectLine) {
        return;
    }

    float a = T.lineAngle * PI / 180.0f;

    Point pivot = getActivePivot();

    Point p1 = {
        pivot.x - 280.0f * cos(a),
        pivot.y - 280.0f * sin(a)
    };

    Point p2 = {
        pivot.x + 280.0f * cos(a),
        pivot.y + 280.0f * sin(a)
    };

    drawLine(
        p1,
        p2,
        {0.92f, 0.48f, 0.18f},
        2.0f
    );
}

// ================= COORDINATE SYSTEM =================

void drawCoordinateSystem(float cx, float cy) {

    Color grid = {0.87f, 0.90f, 0.94f};
    Color axis = {0.40f, 0.47f, 0.56f};

    glLineWidth(1.0f);

    setColor(grid.r, grid.g, grid.b);

    glBegin(GL_LINES);

    for (int i = -200; i <= 200; i += 40) {

        glVertex2f(cx + i, cy - 190);
        glVertex2f(cx + i, cy + 190);

        glVertex2f(cx - 220, cy + i);
        glVertex2f(cx + 220, cy + i);
    }

    glEnd();

    // X and Y axes

    glLineWidth(1.8f);

    setColor(axis.r, axis.g, axis.b);

    glBegin(GL_LINES);

    glVertex2f(cx - 225, cy);
    glVertex2f(cx + 225, cy);

    glVertex2f(cx, cy - 195);
    glVertex2f(cx, cy + 195);

    glEnd();

    setColor(0.25f, 0.31f, 0.39f);

    drawText(cx + 205, cy + 10, "X");
    drawText(cx + 8, cy + 180, "Y");
    drawText(cx + 8, cy - 17, "O");
}

// ================= PANEL DESIGN =================

void drawPanel(float x, float y,
               float w, float h,
               const string& title) {

    fillRect(
        x, y, w, h,
        {0.985f, 0.991f, 1.0f}
    );

    outlineRect(
        x, y, w, h,
        {0.78f, 0.82f, 0.88f},
        1.2f
    );

    fillRect(
        x,
        y + h - 42,
        w,
        42,
        {0.91f, 0.94f, 0.98f}
    );

    drawCenteredText(
        x + w / 2,
        y + h - 27,
        title
    );
}

// ================= DRAW OBJECT IN PANEL =================

void drawShapeInPanel(float cx, float cy,
                      bool transformed) {

    glPushMatrix();

    glTranslatef(cx, cy, 0);

    vector<Point> points;

    if (transformed) {
        points = getTransformedShape();
    }
    else {
        points = originalShape;
    }

    Color fill;

    if (transformed) {
        fill = transformedColors[colorTheme];
    }
    else {
        fill = originalColors[colorTheme];
    }

    Color edge;

    if (transformed) {
        edge = {0.08f, 0.30f, 0.24f};
    }
    else {
        edge = {0.08f, 0.23f, 0.38f};
    }

    drawArbitraryReflectionLine();

    drawPolygon(points, fill, edge);

    if (showVertices) {
        drawVertexMarkers(points, edge, true);
    }

    if (useCustomPivot || pivotEditMode) {
        drawPivotMarker(getActivePivot());
    }

    glPopMatrix();
}

// ================= FORMAT NUMBERS =================

string numberText(float value) {

    ostringstream s;

    s << fixed << setprecision(2) << value;

    return s.str();
}

// ================= STATUS INDICATORS =================

void drawPill(float x, float y,
              const string& label,
              Color c) {

    fillRect(x, y, 110, 23, c);

    drawText(
        x + 8,
        y + 7,
        label,
        GLUT_BITMAP_HELVETICA_10
    );
}

// ================= TRANSFORMATION INFORMATION =================

void drawInformation() {

    fillRect(
        28, 28, 550, 165,
        {0.965f, 0.974f, 0.989f}
    );

    outlineRect(
        28, 28, 550, 165,
        {0.82f, 0.85f, 0.90f}
    );

    setColor(0.12f, 0.18f, 0.27f);

    drawText(
        45, 171,
        "TRANSFORMATION INSPECTOR",
        GLUT_BITMAP_HELVETICA_18
    );

    drawText(45, 145, "Object: " + shapeName);

    drawText(
        45, 122,
        "Translation  X: " + numberText(T.tx) +
        "   Y: " + numberText(T.ty)
    );

    drawText(
        45, 101,
        "Scale        X: " + numberText(T.sx) +
        "   Y: " + numberText(T.sy)
    );

    drawText(
        45, 80,
        "Rotation: " + numberText(T.angle) + " degrees"
    );

    drawText(
        45, 59,
        "Shear        X: " + numberText(T.shx) +
        "   Y: " + numberText(T.shy)
    );

    string flags = string("Reflection: X-axis ") +
        (T.reflectX ? "ON" : "OFF") +
        " | Y-axis " +
        (T.reflectY ? "ON" : "OFF") +
        " | Arbitrary line " +
        (T.reflectLine ? "ON" : "OFF");

    drawText(
        45, 38,
        flags,
        GLUT_BITMAP_HELVETICA_10
    );
}

// ================= KEYBOARD CONTROL PANEL =================

void drawControls() {

    fillRect(
        598, 28, 574, 165,
        {0.965f, 0.974f, 0.989f}
    );

    outlineRect(
        598, 28, 574, 165,
        {0.82f, 0.85f, 0.90f}
    );

    setColor(0.12f, 0.18f, 0.27f);

    drawText(
        615, 171,
        "QUICK CONTROLS",
        GLUT_BITMAP_HELVETICA_18
    );

    drawText(
        615, 145,
        "Arrows: Move | Q/E: Rotate | +/-: Uniform scale"
    );

    drawText(
        615, 124,
        "U/J: X scale | I/K: Y scale | F/G: Axis reflection"
    );

    drawText(
        615, 103,
        "H/N: X shear | V/B: Y shear | 1/2/3: Shape"
    );

    drawText(
        615, 82,
        "A: Animate | Space: Pause | C: Color | M: Vertex labels"
    );

    drawText(
        615, 61,
        "P: Custom pivot | WASD: Move pivot | L: Line reflection"
    );

    drawText(
        615, 40,
        "[ / ]: Line angle | Z/Y: Undo/Redo | R: Reset",
        GLUT_BITMAP_HELVETICA_10
    );
}

// ================= HEADER =================

void drawHeader() {

    fillRect(
        0, 700, WIDTH, 100,
        {0.075f, 0.12f, 0.21f}
    );

    setColor(1.0f, 1.0f, 1.0f);

    drawText(
        40, 755,
        "GEOMETRIC TRANSFORMATION VISUALIZER",
        GLUT_BITMAP_HELVETICA_18
    );

    setColor(0.75f, 0.82f, 0.91f);

    drawText(
        42, 729,
        "Interactive 2D computer graphics laboratory"
    );

    drawPill(
        890, 738,
        animationOn ? "ANIMATION ON" : "ANIMATION OFF",
        animationOn
            ? Color{0.16f, 0.55f, 0.38f}
            : Color{0.30f, 0.37f, 0.47f}
    );

    drawPill(
        1010, 738,
        pivotEditMode ? "EDIT PIVOT" : "PIVOT NORMAL",
        pivotEditMode
            ? Color{0.70f, 0.43f, 0.12f}
            : Color{0.30f, 0.37f, 0.47f}
    );
}

// ================= MAIN DISPLAY =================

void display() {

    glClear(GL_COLOR_BUFFER_BIT);

    drawHeader();

    drawPanel(
        28, 220, 550, 455,
        "01  |  ORIGINAL GEOMETRY"
    );

    drawPanel(
        598, 220, 574, 455,
        "02  |  TRANSFORMED GEOMETRY"
    );

    drawCoordinateSystem(303, 425);
    drawCoordinateSystem(885, 425);

    drawShapeInPanel(303, 425, false);
    drawShapeInPanel(885, 425, true);

    drawInformation();
    drawControls();

    setColor(0.35f, 0.40f, 0.48f);

    drawText(
        30, 205,
        "Pivot: " +
        string(useCustomPivot ? "Custom" : "Centroid") +
        "   |   Color theme: " +
        to_string(colorTheme + 1) +
        "   |   Undo states: " +
        to_string(undoStack.size())
    );

    glutSwapBuffers();
}

// ================= RESET =================

void resetTransformation() {

    T = Transform();

    customPivot = {0.0f, 0.0f};

    useCustomPivot = false;
    pivotEditMode = false;
}

// ================= UNDO AND REDO =================

Snapshot captureSnapshot() {

    return {
        T,
        customPivot,
        useCustomPivot,
        colorTheme,
        selectedShape
    };
}

void restoreSnapshot(const Snapshot& s) {

    T = s.transform;

    customPivot = s.pivot;

    useCustomPivot = s.customPivot;

    colorTheme = s.colorTheme;

    createShape(s.shape);
}

void pushUndo() {

    undoStack.push_back(captureSnapshot());

    if (undoStack.size() > HISTORY_LIMIT) {
        undoStack.erase(undoStack.begin());
    }

    redoStack.clear();
}

void undo() {

    if (undoStack.empty()) {
        return;
    }

    redoStack.push_back(captureSnapshot());

    Snapshot previous = undoStack.back();

    undoStack.pop_back();

    restoreSnapshot(previous);
}

void redo() {

    if (redoStack.empty()) {
        return;
    }

    undoStack.push_back(captureSnapshot());

    Snapshot next = redoStack.back();

    redoStack.pop_back();

    restoreSnapshot(next);
}

// ================= KEYBOARD CONTROLS =================

void keyboard(unsigned char key, int x, int y) {

    if (key == 27) {
        exit(0);
    }

    // Undo and redo

    if (key == 'z' || key == 'Z') {

        undo();

        glutPostRedisplay();

        return;
    }

    if (key == 'y' || key == 'Y') {

        redo();

        glutPostRedisplay();

        return;
    }

    // Custom pivot movement mode.
    // WASD moves the pivot only while pivot editing is active.

    if (pivotEditMode &&
        (key == 'w' || key == 'W' ||
         key == 'a' || key == 'A' ||
         key == 's' || key == 'S' ||
         key == 'd' || key == 'D')) {

        pushUndo();

        useCustomPivot = true;

        if (key == 'w' || key == 'W') {
            customPivot.y += 10;
        }

        if (key == 's' || key == 'S') {
            customPivot.y -= 10;
        }

        if (key == 'a' || key == 'A') {
            customPivot.x -= 10;
        }

        if (key == 'd' || key == 'D') {
            customPivot.x += 10;
        }

        glutPostRedisplay();

        return;
    }

    // UI toggles

    if (key == ' ' ||
        key == 'p' || key == 'P' ||
        key == 'm' || key == 'M' ||
        key == 'a' || key == 'A') {

        if (key == ' ') {

            animationOn = !animationOn;
        }
        else if (key == 'p' || key == 'P') {

            pivotEditMode = !pivotEditMode;

            if (pivotEditMode) {
                useCustomPivot = true;
            }
        }
        else if (key == 'm' || key == 'M') {

            showVertices = !showVertices;
        }
        else if (key == 'a' || key == 'A') {

            animationOn = !animationOn;
        }

        glutPostRedisplay();

        return;
    }

    // Save current state before changing transformations.

    pushUndo();

    switch (key) {

        // Shape selection

        case '1':
            createShape(1);
            resetTransformation();
            break;

        case '2':
            createShape(2);
            resetTransformation();
            break;

        case '3':
            createShape(3);
            resetTransformation();
            break;

        // Rotation

        case 'q':
        case 'Q':
            T.angle += 10;
            break;

        case 'e':
        case 'E':
            T.angle -= 10;
            break;

        // Uniform scaling

        case '+':
        case '=':
            T.sx *= 1.1f;
            T.sy *= 1.1f;
            break;

        case '-':
        case '_':
            T.sx *= 0.9f;
            T.sy *= 0.9f;
            break;

        // X scaling

        case 'u':
        case 'U':
            T.sx *= 1.1f;
            break;

        case 'j':
        case 'J':
            T.sx *= 0.9f;
            break;

        // Y scaling

        case 'i':
        case 'I':
            T.sy *= 1.1f;
            break;

        case 'k':
        case 'K':
            T.sy *= 0.9f;
            break;

        // Reflection about X-axis

        case 'f':
        case 'F':
            T.reflectX = !T.reflectX;
            break;

        // Reflection about Y-axis

        case 'g':
        case 'G':
            T.reflectY = !T.reflectY;
            break;

        // X shearing

        case 'h':
            T.shx += 0.1f;
            break;

        case 'n':
            T.shx -= 0.1f;
            break;

        // Y shearing

        case 'v':
            T.shy += 0.1f;
            break;

        case 'b':
            T.shy -= 0.1f;
            break;

        // Arbitrary-line reflection

        case 'l':
        case 'L':
            T.reflectLine = !T.reflectLine;
            break;

        // Adjust arbitrary reflection line angle

        case '[':
            T.lineAngle -= 5.0f;
            break;

        case ']':
            T.lineAngle += 5.0f;
            break;

        // Change color theme

        case 'c':
        case 'C':
            colorTheme = (colorTheme + 1) % 5;
            break;

        // Reset

        case 'r':
        case 'R':
            resetTransformation();
            break;

        default:

            // Remove unused history entry for an unsupported key.

            undoStack.pop_back();

            break;
    }

    glutPostRedisplay();
}

// ================= ARROW KEY CONTROLS =================

void specialKeys(int key, int x, int y) {

    pushUndo();

    switch (key) {

        case GLUT_KEY_UP:
            T.ty += 10;
            break;

        case GLUT_KEY_DOWN:
            T.ty -= 10;
            break;

        case GLUT_KEY_LEFT:
            T.tx -= 10;
            break;

        case GLUT_KEY_RIGHT:
            T.tx += 10;
            break;

        case GLUT_KEY_PAGE_UP:
            T.angle += 5;
            break;

        case GLUT_KEY_PAGE_DOWN:
            T.angle -= 5;
            break;

        default:
            undoStack.pop_back();
            break;
    }

    glutPostRedisplay();
}

// ================= ANIMATION =================

void animationTimer(int value) {

    if (animationOn) {

        T.angle += animationSpeed * 0.016f;

        if (T.angle >= 360.0f) {
            T.angle -= 360.0f;
        }

        glutPostRedisplay();
    }

    glutTimerFunc(16, animationTimer, 0);
}

// ================= WINDOW RESHAPING =================

void reshape(int w, int h) {

    if (h <= 0) {
        h = 1;
    }

    glViewport(0, 0, w, h);

    float windowAspect =
        static_cast<float>(w) / h;

    float designAspect =
        static_cast<float>(WIDTH) / HEIGHT;

    glMatrixMode(GL_PROJECTION);

    glLoadIdentity();

    // Keep the original coordinate layout proportional
    // when the user resizes the application window.

    if (windowAspect > designAspect) {

        float viewW = HEIGHT * windowAspect;

        glOrtho(
            (WIDTH - viewW) / 2.0,
            (WIDTH + viewW) / 2.0,
            0,
            HEIGHT,
            -1,
            1
        );

    }
    else {

        float viewH = WIDTH / windowAspect;

        glOrtho(
            0,
            WIDTH,
            (HEIGHT - viewH) / 2.0,
            (HEIGHT + viewH) / 2.0,
            -1,
            1
        );
    }

    glMatrixMode(GL_MODELVIEW);

    glLoadIdentity();
}

// ================= INITIALIZATION =================

void initialize() {

    glClearColor(
        0.94f,
        0.96f,
        0.985f,
        1.0f
    );

    glDisable(GL_DEPTH_TEST);

    glEnable(GL_BLEND);

    glBlendFunc(
        GL_SRC_ALPHA,
        GL_ONE_MINUS_SRC_ALPHA
    );

    createShape(1);

    reshape(WIDTH, HEIGHT);
}

// ================= CONSOLE HELP =================

void printControls() {

    cout << "\n====================================================\n";

    cout << "       GEOMETRIC TRANSFORMATION VISUALIZER\n";

    cout << "====================================================\n";

    cout << "\n1 / 2 / 3       Select Triangle / Rectangle / Pentagon";

    cout << "\nArrow keys      Translate object";

    cout << "\nQ / E           Rotate + / - 10 degrees";

    cout << "\n+ / -           Uniform scale up / down";

    cout << "\nU / J           Scale X up / down";

    cout << "\nI / K           Scale Y up / down";

    cout << "\nF / G           Reflect about X / Y axis";

    cout << "\nH / N           Increase / decrease X shear";

    cout << "\nV / B           Increase / decrease Y shear";

    cout << "\nL               Toggle arbitrary-line reflection";

    cout << "\n[ / ]           Change arbitrary reflection line angle";

    cout << "\nP               Toggle custom pivot editing";

    cout << "\nW / A / S / D   Move custom pivot while editing";

    cout << "\nA or Space      Toggle continuous rotation animation";

    cout << "\nC               Cycle object color themes";

    cout << "\nM               Toggle vertex coordinate labels";

    cout << "\nZ / Y           Undo / redo";

    cout << "\nR               Reset transformations and pivot";

    cout << "\nESC             Exit";

    cout << "\n====================================================\n\n";
}

// ================= MAIN FUNCTION =================

int main(int argc, char** argv) {

    glutInit(&argc, argv);

    glutInitDisplayMode(
        GLUT_DOUBLE | GLUT_RGB
    );

    glutInitWindowSize(
        WIDTH,
        HEIGHT
    );

    glutInitWindowPosition(
        100,
        50
    );

    glutCreateWindow(
        "Geometric Transformation Visualizer - Enhanced"
    );

    initialize();

    glutDisplayFunc(display);

    glutReshapeFunc(reshape);

    glutKeyboardFunc(keyboard);

    glutSpecialFunc(specialKeys);

    glutTimerFunc(
        16,
        animationTimer,
        0
    );

    printControls();

    glutMainLoop();

    return 0;
} //C:\msys64\ucrt64\bin\g++.exe main.cpp -o main.exe -IC:\msys64\ucrt64\include -LC:\msys64\ucrt64\lib -lfreeglut -lopengl32 -lglu32