/*
Copyright 2022 Lee Taek Hee (Tech University of Korea)

This program is free software: you can redistribute it and/or modify
it under the terms of the What The Hell License. Do it plz.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY.
*/
#include "stdafx.h"
#include "Dependencies/glew.h"
#include "Dependencies/freeglut.h"
#include "Renderer.h"
#include "Game.h"
#include <Windows.h>
#include <memory>
#include <iostream>
#include <chrono>

namespace
{
    std::unique_ptr<Renderer> renderer;
    std::unique_ptr<Game> game;
    using Clock = std::chrono::steady_clock;
    Clock::time_point previous;
    double accumulator = 0;

    void SyncRepairCursor()
    {
        static bool repairWasOpen = false;
        bool repairIsOpen = game && game->RepairViewOpen();
        if (repairWasOpen != repairIsOpen)
        {
            glutSetCursor(repairIsOpen ? GLUT_CURSOR_LEFT_ARROW : GLUT_CURSOR_INHERIT);
            repairWasOpen = repairIsOpen;
        }
    }

    void RenderScene()
    {
        if (!renderer || !game)
            return;
        SyncRepairCursor();
        game->Draw(*renderer);
        glutSwapBuffers();
    }

    void Tick(int)
    {
        if (!game || !renderer)
            return;
        auto now = Clock::now();
        double elapsed = std::chrono::duration<double>(now - previous).count();
        previous = now;
        DWORD foregroundProcess = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &foregroundProcess);
        if (foregroundProcess != GetCurrentProcessId())
            game->ClearInput();
        accumulator += (std::min)(elapsed, 0.15);
        const double step = 1.0 / 60.0;
        auto updateStart = Clock::now();
        while (accumulator >= step)
        {
            game->Update(static_cast<float>(step));
            accumulator -= step;
        }
        renderer->SetUpdateTime(
            std::chrono::duration<double, std::milli>(Clock::now() - updateStart).count());
        glutPostRedisplay();
        glutTimerFunc(16, Tick, 0);
    }

    void Resize(int width, int height)
    {
        if (renderer)
            renderer->Resize(width, height);
    }

    void KeyDown(unsigned char key, int, int)
    {
        if (game)
            game->KeyDown(key);
    }

    void KeyUp(unsigned char key, int, int)
    {
        if (game)
            game->KeyUp(key);
    }

    void Special(int key, int, int)
    {
        if (game)
            game->SpecialKey(key);
    }

    void SpecialUp(int key, int, int)
    {
        if (game)
            game->SpecialKeyUp(key);
    }

    void Wheel(int, int direction, int, int)
    {
        if (game)
            game->Zoom(direction);
    }

    void Mouse(int button, int state, int x, int y)
    {
        if (game && renderer && button == GLUT_LEFT_BUTTON)
        {
            game->RepairMouseButton(state == GLUT_DOWN,
                renderer->HudPoint(static_cast<float>(x), static_cast<float>(y)));
        }
    }

    void Drag(int x, int y)
    {
        if (game && renderer)
        {
            game->RepairMouseMove(renderer->HudPoint(static_cast<float>(x), static_cast<float>(y)));
        }
    }

    void Entry(int state)
    {
        if (state == GLUT_LEFT && game)
            game->ClearInput();
    }

    void Close()
    {
        if (game)
            game->SaveManually();
        // freeglut invokes this while the window/context still exists.
        renderer.reset();
        game.reset();
    }
}

int main(int argc, char** argv)
{
    glutInit(&argc, argv);
    glutInitContextVersion(3, 3);
    glutInitContextProfile(GLUT_CORE_PROFILE);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA | GLUT_DEPTH | GLUT_MULTISAMPLE);
    glutInitWindowSize(1440, 900);
    glutInitWindowPosition(80, 40);
    glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE, GLUT_ACTION_GLUTMAINLOOP_RETURNS);
    glutCreateWindow("Gray Dawn | Ernheim - Tutorial Prototype");
    glewExperimental = GL_TRUE;
    GLenum glewResult = glewInit();
    // GLEW may leave GL_INVALID_ENUM after probing a core context.
    while (glGetError() != GL_NO_ERROR)
    {
    }
    if (glewResult != GLEW_OK || !GLEW_VERSION_3_3)
    {
        std::cerr << "OpenGL 3.3 and successful GLEW initialization are required.\n";
        MessageBoxW(nullptr,
            L"OpenGL 3.3을 지원하는 그래픽 드라이버가 필요합니다.",
            L"Gray Dawn",
            MB_OK | MB_ICONERROR);
        glutDestroyWindow(glutGetWindow());
        return 1;
    }
    renderer = std::make_unique<Renderer>(1440, 900);
    if (!renderer->IsInitialized())
    {
        MessageBoxW(nullptr,
            L"렌더러 초기화 실패. 콘솔의 셰이더 오류와 실행 폴더의 Shaders 폴더를 확인하세요.",
            L"Gray Dawn",
            MB_OK | MB_ICONERROR);
        renderer.reset();
        glutDestroyWindow(glutGetWindow());
        return 1;
    }
    SceneGraph loadingScene;
    auto lastLoadingFrame = Clock::now() - std::chrono::seconds(1);
    auto showLoading = [&]
    {
        auto now = Clock::now();
        if (std::chrono::duration<double>(now - lastLoadingFrame).count() < .05)
            return;
        lastLoadingFrame = now;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glClearColor(.055f, .065f, .075f, 1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        loadingScene.BeginFrame();
        renderer->BeginHud();
        renderer->BeginScene(loadingScene, loadingScene.Root().Id());
        renderer->Text(540, 400, L"에른하임을 준비하고 있습니다", 30, Color(.9f, .82f, .65f));
        renderer->Text(540, 455, L"잠시 후 여정을 시작합니다.", 20, Color(.65f, .69f, .70f));
        renderer->EndScene();
        renderer->EndHud();
        loadingScene.EndFrame();
        glutSwapBuffers();
    };
    showLoading();
    game = std::make_unique<Game>();
    game->PrepareAssets(*renderer, showLoading);
    glEnable(GL_MULTISAMPLE);
    glutIgnoreKeyRepeat(1);
    glutDisplayFunc(RenderScene);
    glutReshapeFunc(Resize);
    glutKeyboardFunc(KeyDown);
    glutKeyboardUpFunc(KeyUp);
    glutSpecialFunc(Special);
    glutSpecialUpFunc(SpecialUp);
    glutMouseWheelFunc(Wheel);
    glutMouseFunc(Mouse);
    glutMotionFunc(Drag);
    glutEntryFunc(Entry);
    glutCloseFunc(Close);
    previous = Clock::now();
    glutTimerFunc(0, Tick, 0);
    glutMainLoop();
    return 0;
}
