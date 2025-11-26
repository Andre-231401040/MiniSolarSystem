#include <glut.h>
#include <cmath>
#include <vector>
#include <ctime>
#include <string>
#include <sstream>

struct Planet {
    float distance;     // from sun (units)
    float radius;       // spherical radius
    float orbitSpeed;   // degrees per second
    float rotationSpeed; // degrees per second (self rotation)
    float orbitAngle;   // current orbit angle (deg)
    float rotationAngle; // current self-rotation angle (deg)
    float color[4];
    bool hasRings;
    std::string name;
};

std::vector<Planet> planets;
float globalSpeed = 1.0f;
bool paused = false;
int lastTime = 0;

// Camera in spherical coordinates around origin
float camRadius = 96.0f;
float camAzimuth = 0.0f; // degrees around Y axis
float camPolar = 75.0f;  // degrees from Y axis downwards (0 = top)
float camPanX = 0.0f;    // small translation if needed
float camPanY = 0.0f;

int windowWidth = 1280;
int windowHeight = 720;

int starCount = 500;
std::vector<float> stars; // x,y,z coordinates for background stars

// Lighting
GLfloat lightPos[] = { 0.0f, 0.0f, 0.0f, 1.0f };

float deg2rad(float d) { return d * 3.14159265f / 180.0f; }

void initStars() {
    stars.clear();
    srand((unsigned)time(NULL));
    for (int i = 0; i < starCount; ++i) {
        float r = 180.0f + (rand() % 300); // radius spread
        float theta = ((float)rand() / RAND_MAX) * 2.0f * 3.14159f;
        float phi = ((float)rand() / RAND_MAX) * 3.14159f;
        float x = r * sin(phi) * cos(theta);
        float y = r * sin(phi) * sin(theta);
        float z = r * cos(phi);
        // distribute behind and in front
        if (rand() % 2 == 0) z = -z;
        stars.push_back(x);
        stars.push_back(y);
        stars.push_back(z);
    }
}

void drawTextOnScreen(const std::string& s, int x, int y) {
    // Use window coordinates (0,0) at lower-left
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, windowWidth, 0, windowHeight, -1, 1);

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    glColor3f(1.0f, 1.0f, 1.0f);
    glRasterPos2i(x, y);
    for (char c : s) {
        glutBitmapCharacter(GLUT_BITMAP_HELVETICA_12, c);
    }

    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
}

void drawOrbit(float distance) {
    glDisable(GL_LIGHTING);
    glColor3f(0.55f, 0.55f, 0.65f);
    glBegin(GL_LINE_LOOP);
    int slices = 180;
    for (int i = 0; i < slices; ++i) {
        float theta = 2.0f * 3.14159265f * float(i) / float(slices);
        float x = distance * cos(theta);
        float z = distance * sin(theta);
        glVertex3f(x, 0.0f, z);
    }
    glEnd();
    glEnable(GL_LIGHTING);
}

void setMaterialColor(const float color[4]) {
    GLfloat ambient[4] = { color[0] * 0.25f, color[1] * 0.25f, color[2] * 0.25f, color[3] };
    GLfloat diffuse[4] = { color[0], color[1], color[2], color[3] };
    GLfloat specular[4] = { 0.3f,0.3f,0.3f,1.0f };
    GLfloat shininess = 20.0f;
    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT, ambient);
    glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, diffuse);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, specular);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, shininess);
}

// draw ring using GLU disk with inner/outer radius
void drawRing(float innerR, float outerR) {
    GLUquadric* q = gluNewQuadric();
    glPushMatrix();
    gluDisk(q, innerR, outerR, 64, 1);
    glPopMatrix();
    gluDeleteQuadric(q);
}

void drawStars() {
    glDisable(GL_LIGHTING);
    glPointSize(2.0f);
    glBegin(GL_POINTS);
    // slightly bluish-tinted stars for nicer look
    for (int i = 0; i < (int)stars.size(); i += 3) {
        float brightness = 0.7f + (rand() % 30) / 100.0f;
        glColor3f(0.9f * brightness, 0.95f * brightness, 1.0f * brightness);
        glVertex3f(stars[i], stars[i + 1], stars[i + 2]);
    }
    glEnd();
    glEnable(GL_LIGHTING);
}

void drawPlanet(const Planet& p) {
    glPushMatrix();
    float x = p.distance * cos(deg2rad(p.orbitAngle));
    float z = p.distance * sin(deg2rad(p.orbitAngle));
    glTranslatef(x, 0.0f, z);

    // Planet self-rotation tilt and rotation
    glRotatef(25.0f, 0.0f, 0.0f, 1.0f);
    glRotatef(p.rotationAngle, 0.0f, 1.0f, 0.0f);

    setMaterialColor(p.color);

    GLUquadric* quad = gluNewQuadric();
    gluQuadricNormals(quad, GLU_SMOOTH);
    gluSphere(quad, p.radius, 36, 36);
    gluDeleteQuadric(quad);

    if (p.hasRings) {
        glPushMatrix();
        glRotatef(70.0f, 1.0f, 0.0f, 0.0f);
        GLfloat ringMat[4] = { 0.8f * p.color[0], 0.8f * p.color[1], 0.7f * p.color[2], 1.0f };
        glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE, ringMat);
        glColor4fv(ringMat);
        drawRing(p.radius * 1.4f, p.radius * 2.5f);
        glPopMatrix();
    }

    glPopMatrix();
}

// draw sun with "lava" spots and corona
void drawSun(float timeSec) {
    glPushMatrix();
    // Emissive sun base
    GLfloat sunColor[4] = { 1.0f, 0.85f, 0.2f, 1.0f };
    setMaterialColor(sunColor);
    GLfloat emit[4] = { 0.9f, 0.55f, 0.15f, 1.0f };
    glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, emit);

    GLUquadric* q = gluNewQuadric();
    gluSphere(q, 5.5f, 64, 64);
    gluDeleteQuadric(q);

    // Turn off strong emission for overlays
    GLfloat noEmit[4] = { 0,0,0,1.0f };
    glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, noEmit);

    // Draw several rotating "lava spots" as slightly protruding small spheres
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    int spots = 12;
    for (int i = 0; i < spots; ++i) {
        float ang = timeSec * 30.0f + i * (360.0f / spots);
        float theta = deg2rad(ang);
        float phi = deg2rad(20.0f + (i % 5) * 10.0f);
        float sx = (5.5f + 0.15f) * sin(phi) * cos(theta);
        float sy = (5.5f + 0.15f) * cos(phi);
        float sz = (5.5f + 0.15f) * sin(phi) * sin(theta);

        glPushMatrix();
        glTranslatef(sx, sy, sz);
        // Make spot color animated
        float flicker = 0.6f + 0.4f * ((sin(timeSec * 4.0f + i) + 1.0f) * 0.5f);
        GLfloat spotCol[4] = { 1.0f, 0.5f * flicker, 0.1f * flicker, 0.9f };
        glColor4fv(spotCol);
        setMaterialColor(spotCol);
        GLUquadric* sq = gluNewQuadric();
        gluSphere(sq, 0.45f, 12, 12);
        gluDeleteQuadric(sq);
        glPopMatrix();
    }

    // Corona: semi-transparent larger sphere (scaled normals disabled)
    glPushMatrix();
    glColor4f(1.0f, 0.6f, 0.1f, 0.12f);
    // draw a translucent sphere by drawing many scaled shells
    for (int i = 1; i <= 3; ++i) {
        float s = 6.0f + i * 0.8f;
        glPushMatrix();
        glScalef(s / 5.5f, s / 5.5f, s / 5.5f);
        GLUquadric* cq = gluNewQuadric();
        gluQuadricNormals(cq, GLU_SMOOTH);
        gluSphere(cq, 5.5f, 32, 32);
        gluDeleteQuadric(cq);
        glPopMatrix();
    }
    glPopMatrix();

    glDisable(GL_BLEND);
    glPopMatrix();
}

void updateScene() {
    int now = glutGet(GLUT_ELAPSED_TIME);
    if (lastTime == 0) lastTime = now;
    float dt = (now - lastTime) / 1000.0f; // seconds
    lastTime = now;
    if (!paused) {
        for (auto& p : planets) {
            p.orbitAngle += p.orbitSpeed * dt * globalSpeed;
            if (p.orbitAngle >= 360.0f) p.orbitAngle -= 360.0f;
            p.rotationAngle += p.rotationSpeed * dt * globalSpeed;
            if (p.rotationAngle >= 360.0f) p.rotationAngle -= 360.0f;
        }
    }
    glutPostRedisplay();
}

// Helper for labels
bool projectToScreen(double objx, double objy, double objz, double& winx, double& winy, double& winz) {
    GLdouble model[16], proj[16];
    GLint view[4];
    glGetDoublev(GL_MODELVIEW_MATRIX, model);
    glGetDoublev(GL_PROJECTION_MATRIX, proj);
    glGetIntegerv(GL_VIEWPORT, view);
    return (gluProject(objx, objy, objz, model, proj, view, &winx, &winy, &winz) == GL_TRUE);
}

void display() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // Setup camera
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    // Convert spherical camera coordinates to Cartesian
    float az = deg2rad(camAzimuth);
    float pol = deg2rad(camPolar);
    float cx = camRadius * sin(pol) * cos(az) + camPanX;
    float cy = camRadius * cos(pol) + camPanY;
    float cz = camRadius * sin(pol) * sin(az);

    gluLookAt(cx, cy, cz,   // eye
        camPanX, 0.0f + camPanY, 0.0f,  // center (origin)
        0.0f, 1.0f, 0.0f); // up

    // Draw background stars first (no lighting)
    drawStars();

    // Enable lighting for scene
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glLightfv(GL_LIGHT0, GL_POSITION, lightPos);

    // Draw orbit lines
    glLineWidth(1.0f);
    for (auto& p : planets) {
        glPushMatrix();
        drawOrbit(p.distance);
        glPopMatrix();
    }

    // Calculate time for sun animation
    float tsec = glutGet(GLUT_ELAPSED_TIME) / 1000.0f;

    // Draw sun (at origin)
    drawSun(tsec);

    // Draw planets
    for (auto& p : planets) {
        drawPlanet(p);
    }

    // Draw labels (white) — project each object's top position to screen and render text
    glDisable(GL_LIGHTING);
    for (const auto& p : planets) {
        // compute world pos of planet top (a bit above sphere)
        float x = p.distance * cos(deg2rad(p.orbitAngle));
        float z = p.distance * sin(deg2rad(p.orbitAngle));
        float y = p.radius + 0.6f; // above planet
        double winx, winy, winz;
        if (projectToScreen(x, y, z, winx, winy, winz)) {
            int sx = static_cast<int>(winx);
            // OpenGL's window Y is bottom-left; gluProject returns that
            int sy = static_cast<int>(winy);
            // draw label slightly above pixel
            drawTextOnScreen(p.name, sx + 4, sy + 4);
        }
    }
    // Sun label
    {
        double winx, winy, winz;
        if (projectToScreen(0.0, 6.4, 0.0, winx, winy, winz)) {
            drawTextOnScreen(std::string("Sun"), (int)winx + 4, (int)winy + 4);
        }
    }
    glEnable(GL_LIGHTING);

    glutSwapBuffers();
}

void reshape(int w, int h) {
    windowWidth = w; windowHeight = h;
    if (h == 0) h = 1;
    float ratio = (float)w / (float)h;
    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(45.0, ratio, 1.0, 1000.0);
    glMatrixMode(GL_MODELVIEW);
}

void keyboard(unsigned char key, int x, int y) {
    if (key == 27) { // ESC
        exit(0);
    }
    else if (key == ' ') {
        paused = !paused;
    }
    else if (key == 'C' || key == 'c') {
        globalSpeed *= 1.25f;
    }
    else if (key == 'L' || key == 'l') {
        globalSpeed /= 1.25f;
    }
    else if (key == 'f' || key == 'F') {
        glutFullScreen();
    }
}

void specialKeys(int key, int x, int y) {
    float deltaDeg = 6.0f; // how much to orbit per key press
    switch (key) {
    case GLUT_KEY_LEFT:
        // horizontal orbit clockwise
        camAzimuth += deltaDeg;
        break;
    case GLUT_KEY_RIGHT:
        // horizontal orbit counter-clockwise
        camAzimuth -= deltaDeg;
        break;
    case GLUT_KEY_UP:
        // vertical orbit clockwise
        camPolar -= deltaDeg;
        if (camPolar < 5.0f) camPolar = 5.0f;
        break;
    case GLUT_KEY_DOWN:
        // vertical orbit counter-clockwise
        camPolar += deltaDeg;
        if (camPolar > 175.0f) camPolar = 175.0f;
        break;
    }
    // normalize azimuth
    if (camAzimuth < 0.0f) camAzimuth += 360.0f;
    if (camAzimuth >= 360.0f) camAzimuth -= 360.0f;
    glutPostRedisplay();
}

void mouse(int button, int state, int x, int y) {
    // freeglut mouse wheel uses button 3 (up) and 4 (down)
    if (state == GLUT_DOWN) {
        if (button == 3) { // scroll up
            camRadius -= 6.0f;
            if (camRadius < 15.0f) camRadius = 15.0f;
        }
        else if (button == 4) { // scroll down
            camRadius += 6.0f;
            if (camRadius > 800.0f) camRadius = 800.0f;
        }
    }
    glutPostRedisplay();
}

// Initialization
void setupPlanets() {
    planets.clear();
    planets.push_back({ 10.0f, 0.8f, 120.0f, 80.0f, 0.0f, 0.0f, {0.6f,0.6f,0.6f,1.0f}, false, "Mercury" });
    planets.push_back({ 14.0f, 1.2f, 90.0f, -10.0f, 0.0f, 0.0f, {0.9f,0.6f,0.3f,1.0f}, false, "Venus" });
    planets.push_back({ 18.0f, 1.4f, 70.0f, 60.0f, 0.0f, 0.0f, {0.2f,0.5f,0.9f,1.0f}, false, "Earth" });
    planets.push_back({ 22.0f, 1.0f, 55.0f, 100.0f, 0.0f, 0.0f, {0.9f,0.3f,0.2f,1.0f}, false, "Mars" });
    planets.push_back({ 30.0f, 3.2f, 30.0f, 200.0f, 0.0f, 0.0f, {0.9f,0.7f,0.5f,1.0f}, false, "Jupiter" });
    planets.push_back({ 38.0f, 2.8f, 22.0f, 150.0f, 0.0f, 0.0f, {0.9f,0.85f,0.6f,1.0f}, true, "Saturn" });
    planets.push_back({ 46.0f, 2.0f, 18.0f, 120.0f, 0.0f, 0.0f, {0.5f,0.9f,0.95f,1.0f}, true, "Uranus" });
    planets.push_back({ 54.0f, 1.9f, 14.0f, 110.0f, 0.0f, 0.0f, {0.3f,0.4f,0.9f,1.0f}, false, "Neptune" });
}

void initGL() {
    glEnable(GL_DEPTH_TEST);
    glShadeModel(GL_SMOOTH);
    glEnable(GL_NORMALIZE);

    // Light setup
    GLfloat ambientLight[] = { 0.08f, 0.08f, 0.09f, 1.0f };
    GLfloat diffuseLight[] = { 0.95f, 0.95f, 0.9f, 1.0f };
    GLfloat specular[] = { 0.7f, 0.7f, 0.7f, 1.0f };
    glLightfv(GL_LIGHT0, GL_AMBIENT, ambientLight);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, diffuseLight);
    glLightfv(GL_LIGHT0, GL_SPECULAR, specular);
    glLightfv(GL_LIGHT0, GL_POSITION, lightPos);

    // Smooth lines
    glEnable(GL_LINE_SMOOTH);

    // Background clear color (space) - less dark as requested
    glClearColor(0.06f, 0.08f, 0.17f, 1.0f);

    // Initialize scene objects
    setupPlanets();
    initStars();
}

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA | GLUT_DEPTH);
    glutInitWindowSize(windowWidth, windowHeight);
    glutInitWindowPosition(100, 100);
    glutCreateWindow("Mini Solar System - OpenGL (FreeGLUT)");

    initGL();

    // Callbacks
    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutSpecialFunc(specialKeys);
    glutMouseFunc(mouse);
    glutIdleFunc(updateScene);

    // Start in fullscreen
    glutFullScreen();

    lastTime = glutGet(GLUT_ELAPSED_TIME);

    glutMainLoop();
    return 0;
}