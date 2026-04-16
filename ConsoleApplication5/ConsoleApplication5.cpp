#include <windows.h>
#include <GL/gl.h>
#include <GL/glu.h>
#include <glut.h>
#include <cmath>
#include <cstdio>
#include <clocale>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

// WINDOW IDS
int win1, win2;

// Размеры окон
int winW1 = 600, winH1 = 600;
int winW2 = 600, winH2 = 600;

// Параметры камеры для Window 2 (ортографическая с вращением)
static float angle2 = 0.0f;
static float radius2 = 8.0f;
static float camY2 = 2.0f;
static float oldX2 = 0.f;
static float oldY2 = 0.f;
static bool dragging2 = false;

// ID текстур
GLuint textureGrass = 0;  // для верхней грани
GLuint textureDirt = 0;   // для правой боковой грани

// Массив вершин куба
GLfloat vertices[][3] = {
    {-1.0, -1.0, -1.0},  // 0
    { 1.0, -1.0, -1.0},  // 1
    { 1.0,  1.0, -1.0},  // 2
    {-1.0,  1.0, -1.0},  // 3
    {-1.0, -1.0,  1.0},  // 4
    { 1.0, -1.0,  1.0},  // 5
    { 1.0,  1.0,  1.0},  // 6
    {-1.0,  1.0,  1.0}   // 7
};

// Цвета граней (FLAT - без интерполяции)
GLfloat faceColors[][3] = {
    {1.0, 0.0, 0.0},  // передняя - красный
    {0.0, 1.0, 0.0},  // задняя - зеленый
    {0.0, 0.0, 1.0},  // нижняя - синий
    {1.0, 1.0, 0.0},  // верхняя - желтый (будет заменено текстурой)
    {1.0, 0.0, 1.0},  // левая - пурпурный
    {0.0, 1.0, 1.0}   // правая - голубой (будет заменено текстурой)
};

// Индексы вершин для каждой грани
int faces[][4] = {
    {0, 1, 2, 3},  // передняя (z = -1)
    {4, 7, 6, 5},  // задняя (z = 1)
    {0, 4, 5, 1},  // нижняя (y = -1)
    {3, 2, 6, 7},  // верхняя (y = 1) - текстура grass
    {0, 3, 7, 4},  // левая (x = -1)
    {1, 5, 6, 2}   // правая (x = 1) - текстура dirt
};

// Координаты текстур для граней
GLfloat texCoords[][2] = {
    {0.0, 0.0},  // нижний левый
    {1.0, 0.0},  // нижний правый
    {1.0, 1.0},  // верхний правый
    {0.0, 1.0}   // верхний левый
};

GLuint loadTexture(const char* filename)
{
    printf("Загрузка текстуры: %s\n", filename);

    int width, height, channels;
    unsigned char* data = stbi_load(filename, &width, &height, &channels, 0);

    if (!data) {
        printf("  ОШИБКА: Не удалось загрузить файл %s\n", filename);
        printf("  Проверьте: существует ли файл в текущей директории?\n");
        return 0;
    }

    printf("  Файл загружен успешно!\n");
    printf("  Размер: %d x %d пикселей\n", width, height);
    printf("  Каналов: %d\n", channels);

    GLenum format;
    if (channels == 1) {
        format = GL_RED;
        printf("  Формат: GL_RED (оттенки серого)\n");
    }
    else if (channels == 3) {
        format = GL_RGB;
        printf("  Формат: GL_RGB (цветное изображение)\n");
    }
    else if (channels == 4) {
        format = GL_RGBA;
        printf("  Формат: GL_RGBA (с альфа-каналом)\n");
    }
    else {
        format = GL_RGB;
        printf("  Формат: GL_RGB (нестандартный, принудительно)\n");
    }

    GLuint textureID;
    glGenTextures(1, &textureID);
    glBindTexture(GL_TEXTURE_2D, textureID);

    // Настройка параметров текстуры БЕЗ мипмаппинга
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    // Загрузка данных в текстуру
    glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);

    // Проверка на ошибки OpenGL
    GLenum error = glGetError();
    if (error != GL_NO_ERROR) {
        printf("  ПРЕДУПРЕЖДЕНИЕ: Ошибка OpenGL при создании текстуры: 0x%x\n", error);
    }
    else {
        printf("  Текстура успешно создана (ID: %d)\n", textureID);
    }

    stbi_image_free(data);
    printf("  Память освобождена\n");

    return textureID;
}

// Рисование одной грани с текстурой (для Window 2)
void drawFaceWithTexture(int faceIndex, bool useTexture, GLuint textureID)
{
    if (useTexture && textureID != 0) {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, textureID);
        glColor3f(1.0, 1.0, 1.0); // Белый цвет для корректного отображения текстуры
    }
    else {
        glDisable(GL_TEXTURE_2D);
        glColor3fv(faceColors[faceIndex]);
    }

    glBegin(GL_POLYGON);
    for (int i = 0; i < 4; i++)
    {
        if (useTexture && textureID != 0) {
            glTexCoord2fv(texCoords[i]);
        }
        int vertexIndex = faces[faceIndex][i];
        glVertex3fv(vertices[vertexIndex]);
    }
    glEnd();
}

// Рисование куба с текстурами для Window 2
void drawCubeWithTextures()
{
    for (int i = 0; i < 6; i++)
    {
        bool useTexture = false;
        GLuint textureID = 0;

        // Верхняя грань (индекс 3) - текстура grass
        if (i == 3 && textureGrass != 0) {
            useTexture = true;
            textureID = textureGrass;
        }
        // Правая грань (индекс 5) - текстура dirt
        else if (i == 5 && textureDirt != 0) {
            useTexture = true;
            textureID = textureDirt;
        }

        drawFaceWithTexture(i, useTexture, textureID);
    }
    glDisable(GL_TEXTURE_2D);
}

// Рисование куба без текстур (для Window 1)
void drawCube()
{
    glDisable(GL_TEXTURE_2D);
    for (int i = 0; i < 6; i++)
    {
        glBegin(GL_POLYGON);
        glColor3fv(faceColors[i]);
        for (int j = 0; j < 4; j++)
        {
            int vertexIndex = faces[i][j];
            glVertex3fv(vertices[vertexIndex]);
        }
        glEnd();
    }
}

// Функция для установки области просмотра
void setViewport(int x, int y, int w, int h)
{
    glViewport(x, y, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
}

// ОРТОГРАФИЧЕСКАЯ ПРОЕКЦИЯ (вид спереди)
void setupOrthographic(int w, int h)
{
    if (w > h)
        glOrtho(-2.5, 2.5, -2.5 * h / w, 2.5 * h / w, 1.0, 15.0);
    else
        glOrtho(-2.5 * w / h, 2.5 * w / h, -2.5, 2.5, 1.0, 15.0);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAt(0.0, 0.0, 5.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0);
}

// ИЗОМЕТРИЧЕСКАЯ ПРОЕКЦИЯ
void setupIsometric(int w, int h)
{
    if (w > h)
        glOrtho(-2.5, 2.5, -2.5 * h / w, 2.5 * h / w, 1.0, 15.0);
    else
        glOrtho(-2.5 * w / h, 2.5 * w / h, -2.5, 2.5, 1.0, 15.0);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAt(5.0, 5.0, 5.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0);
}

// ДИМЕТРИЧЕСКАЯ ПРОЕКЦИЯ
void setupDimetric(int w, int h)
{
    if (w > h)
        glOrtho(-3.5, 3.5, -3.5 * h / w, 3.5 * h / w, 1.0, 15.0);
    else
        glOrtho(-3.5 * w / h, 3.5 * w / h, -3.5, 3.5, 1.0, 15.0);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    glTranslatef(0.0, 0.0, -3.0);
    glRotatef(15.38, 1.0, 0.0, 0.0);
    glRotatef(15.96, 0.0, 1.0, 0.0);
    glScalef(1.0, 1.0, 1);

    drawCube();
}

// ПЕРСПЕКТИВНАЯ ПРОЕКЦИЯ (статичная)
void setupPerspective(int w, int h)
{
    gluPerspective(45.0, (double)w / (double)h, 1.0, 20.0);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAt(5.0, 4.0, 6.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0);
}

// Display для Window 1 (4 проекции)
void display1()
{
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glShadeModel(GL_FLAT);

    int halfW = winW1 / 2;
    int halfH = winH1 / 2;

    setViewport(0, halfH, halfW, halfH);
    setupOrthographic(halfW, halfH);
    drawCube();

    setViewport(halfW, halfH, halfW, halfH);
    setupIsometric(halfW, halfH);
    drawCube();

    setViewport(0, 0, halfW, halfH);
    setupDimetric(halfW, halfH);
    drawCube();

    setViewport(halfW, 0, halfW, halfH);
    setupPerspective(halfW, halfH);
    drawCube();

    glutSwapBuffers();
}

// Reshape для Window 1
void reshape1(int w, int h)
{
    winW1 = w;
    winH1 = h;
    glViewport(0, 0, w, h);
}

// Keyboard handler для Window 1
void keyboard1(unsigned char key, int x, int y)
{
    glutSetWindow(win1);

    switch (key)
    {
    case 27:
        exit(0);
        break;
    }
    glutPostRedisplay();
}

// Init Window 1
void init1()
{
    glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
}

// Display для Window 2
void display2()
{
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glShadeModel(GL_SMOOTH);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();

    // Ортографическая проекция
    if (winW2 > winH2)
        glOrtho(-3.0, 3.0, -3.0 * winH2 / winW2, 3.0 * winH2 / winW2, 1.0, 15.0);
    else
        glOrtho(-3.0 * winW2 / winH2, 3.0 * winW2 / winH2, -3.0, 3.0, 1.0, 15.0);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    // Камера с вращением
    gluLookAt(radius2 * sin(angle2), camY2, radius2 * cos(angle2),
        0.0, 0.0, 0.0,
        0.0, 1.0, 0.0);

    drawCubeWithTextures();

    glutSwapBuffers();
}

// Mouse для Window 2
void mouse2(int button, int state, int x, int y)
{
    glutSetWindow(win2);

    if (button == GLUT_LEFT_BUTTON)
    {
        if (state == GLUT_DOWN)
        {
            dragging2 = true;
            oldX2 = x;
            oldY2 = y;
        }
        else
            dragging2 = false;
    }
}

// Motion для Window 2 (вращение)
void motion2(int x, int y)
{
    if (!dragging2) return;

    float dx = x - oldX2;
    float dy = y - oldY2;

    angle2 += dx * 0.01f;
    camY2 += dy * 0.03f;

    if (camY2 < -3.0f) camY2 = -3.0f;
    if (camY2 > 5.0f) camY2 = 5.0f;

    oldX2 = x;
    oldY2 = y;

    glutSetWindow(win2);
    glutPostRedisplay();
}

// Keyboard для Window 2
void keyboard2(unsigned char key, int x, int y)
{
    glutSetWindow(win2);

    switch (key)
    {
    case 'w':
    case 'W':
        radius2 -= 0.3f;
        if (radius2 < 3.0f) radius2 = 3.0f;
        break;

    case 's':
    case 'S':
        radius2 += 0.3f;
        if (radius2 > 12.0f) radius2 = 12.0f;
        break;

    case 'r':
    case 'R':
        angle2 = 0.0f;
        radius2 = 8.0f;
        camY2 = 2.0f;
        break;

    case 27:
        exit(0);
        break;
    }

    glutPostRedisplay();
}

// Reshape для Window 2
void reshape2(int w, int h)
{
    winW2 = w;
    winH2 = h;
    glViewport(0, 0, w, h);
}

// Init Window 2
void init2()
{
    printf("\n========================================\n");
    printf("Инициализация Window 2\n");
    printf("========================================\n");

    glClearColor(0.2f, 0.2f, 0.2f, 1.0f);

    // Загрузка текстур с отладочными сообщениями
    printf("\n--- Загрузка текстур ---\n");
    textureGrass = loadTexture("grass.jpg");
    textureDirt = loadTexture("dirt.jpg");

    printf("\n--- Статус загрузки ---\n");
    if (textureGrass != 0) {
        printf("✓ Текстура grass.jpg: ЗАГРУЖЕНА (ID: %d)\n", textureGrass);
    }
    else {
        printf("✗ Текстура grass.jpg: НЕ ЗАГРУЖЕНА\n");
        printf("  Попробуйте переименовать файл в grass.jpg или grass.jpeg\n");
    }

    if (textureDirt != 0) {
        printf("✓ Текстура dirt.jpg: ЗАГРУЖЕНА (ID: %d)\n", textureDirt);
    }
    else {
        printf("✗ Текстура dirt.jpg: НЕ ЗАГРУЖЕНА\n");
        printf("  Попробуйте переименовать файл в dirt.jpg или dirt.jpeg\n");
    }

    printf("\n--- Информация об OpenGL ---\n");
    const char* vendor = (const char*)glGetString(GL_VENDOR);
    const char* renderer = (const char*)glGetString(GL_RENDERER);
    printf("Производитель: %s\n", vendor ? vendor : "Неизвестно");
    printf("Устройство: %s\n", renderer ? renderer : "Неизвестно");

    printf("\n========================================\n\n");
}

int main(int argc, char** argv)
{
    setlocale(LC_ALL, "Rus");

    printf("\n========================================\n");
    printf("Запуск приложения\n");
    printf("========================================\n");

    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);

    // WINDOW 1 - 4 проекции в одном окне
    printf("\nСоздание Window 1...\n");
    glutInitWindowSize(600, 600);
    glutInitWindowPosition(50, 50);
    win1 = glutCreateWindow("Window 1 - 4 Projections");
    init1();
    glutDisplayFunc(display1);
    glutReshapeFunc(reshape1);
    glutKeyboardFunc(keyboard1);
    printf("Window 1 создан\n");

    // WINDOW 2 - Ортографическая проекция с вращением и текстурами
    printf("Создание Window 2...\n");
    glutInitWindowSize(600, 600);
    glutInitWindowPosition(680, 50);
    win2 = glutCreateWindow("Window 2 - Textured Cube (Drag to rotate)");
    init2();
    glutDisplayFunc(display2);
    glutReshapeFunc(reshape2);
    glutMouseFunc(mouse2);
    glutMotionFunc(motion2);
    glutKeyboardFunc(keyboard2);
    printf("Window 2 создан\n");

    const char* version = (const char*)glGetString(GL_VERSION);
    printf("\nOpenGL версия: %s\n", version ? version : "Неизвестно");

    printf("\n========================================\n");
    printf("УПРАВЛЕНИЕ\n");
    printf("========================================\n");
    printf("Window 1 (4 проекции):\n");
    printf("  Левый верхний - ОРТОГРАФИЧЕСКАЯ (вид спереди)\n");
    printf("  Правый верхний - ИЗОМЕТРИЧЕСКАЯ\n");
    printf("  Левый нижний - ДИМЕТРИЧЕСКАЯ\n");
    printf("  Правый нижний - ПЕРСПЕКТИВНАЯ (статичная)\n");
    printf("\nWindow 2 (Текстурный куб):\n");
    printf("  Верхняя грань - текстура grass.jpg\n");
    printf("  Правая грань - текстура dirt.jpg\n");
    printf("  ЛКМ + drag - вращение камеры\n");
    printf("  ESC - выход\n");
    printf("========================================\n\n");

    printf("Совет: Убедитесь, что файлы grass.jpg и dirt.jpg находятся в той же папке, что и исполняемый файл!\n");
    printf("Текущая рабочая директория: ");
    system("cd");
    printf("\n\n");

    glutMainLoop();
    return 0;
}