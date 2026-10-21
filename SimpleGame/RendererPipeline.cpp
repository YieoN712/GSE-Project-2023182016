#include "stdafx.h"
#include "Renderer.h"
#include <iostream>

void Renderer::DeleteTargets()
{
    glDeleteFramebuffers(1, &sceneFbo);
    glDeleteTextures(1, &sceneColor);
    glDeleteTextures(1, &sceneDepth);
    glDeleteFramebuffers(2, bloomFbo);
    glDeleteTextures(2, bloomColor);
    sceneFbo = sceneColor = sceneDepth = 0;
    bloomFbo[0] = bloomFbo[1] = bloomColor[0] = bloomColor[1] = 0;
    targetsReady = false;
}

bool Renderer::CreateTargets()
{
    DeleteTargets();
    glActiveTexture(GL_TEXTURE0);
    auto texture = [&](GLuint& id, int w, int h, bool depth)
    {
        glGenTextures(1, &id);
        glBindTexture(GL_TEXTURE_2D, id);
        glTexImage2D(GL_TEXTURE_2D,
            0,
            depth ? GL_DEPTH_COMPONENT24 : GL_RGBA16F,
            w,
            h,
            0,
            depth ? GL_DEPTH_COMPONENT : GL_RGBA,
            GL_FLOAT,
            nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, depth ? GL_NEAREST : GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, depth ? GL_NEAREST : GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    };
    texture(sceneColor, width, height, false);
    texture(sceneDepth, width, height, true);
    glGenFramebuffers(1, &sceneFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, sceneFbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sceneColor, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, sceneDepth, 0);
    bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glGenFramebuffers(2, bloomFbo);
    for (int i = 0; i < 2; ++i)
    {
        texture(bloomColor[i], (std::max)(1, width / 2), (std::max)(1, height / 2), false);
        glBindFramebuffer(GL_FRAMEBUFFER, bloomFbo[i]);
        glFramebufferTexture2D(GL_FRAMEBUFFER,
            GL_COLOR_ATTACHMENT0,
            GL_TEXTURE_2D,
            bloomColor[i],
            0);
        complete = complete && glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (!complete)
        std::cerr << "HDR render target allocation failed.\n";
    targetsReady = complete;
    return complete;
}

bool Renderer::CreateShadowTarget()
{
    glGenTextures(1, &shadowDepth);
    glBindTexture(GL_TEXTURE_2D, shadowDepth);
    glTexImage2D(GL_TEXTURE_2D,
        0,
        GL_DEPTH_COMPONENT24,
        ShadowSize,
        ShadowSize,
        0,
        GL_DEPTH_COMPONENT,
        GL_FLOAT,
        nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    const float border[4] = {1, 1, 1, 1};
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, border);
    glGenFramebuffers(1, &shadowFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowDepth, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (!complete)
        std::cerr << "Shadow target allocation failed.\n";
    return complete;
}

void Renderer::Composite()
{
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glBindVertexArray(fullscreenVao);
    glUseProgram(blurProgram);
    glUniform1i(glGetUniformLocation(blurProgram, "u_Image"), 0);
    glViewport(0, 0, (std::max)(1, width / 2), (std::max)(1, height / 2));
    for (int pass = 0; pass < 2; ++pass)
    {
        int destination = pass % 2;
        glBindFramebuffer(GL_FRAMEBUFFER, bloomFbo[destination]);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, pass == 0 ? sceneColor : bloomColor[1 - destination]);
        glUniform1i(glGetUniformLocation(blurProgram, "u_Extract"), pass == 0 ? 1 : 0);
        glUniform1i(glGetUniformLocation(blurProgram, "u_Horizontal"), pass % 2 == 0 ? 1 : 0);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, width, height);
    glUseProgram(postProgram);
    GLuint textures[3] = {sceneColor, bloomColor[1], sceneDepth};
    const char* names[3] = {"u_Scene", "u_Bloom", "u_Depth"};
    for (int i = 0; i < 3; ++i)
    {
        glActiveTexture(GL_TEXTURE0 + i);
        glBindTexture(GL_TEXTURE_2D, textures[i]);
        glUniform1i(glGetUniformLocation(postProgram, names[i]), i);
    }
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glActiveTexture(GL_TEXTURE0);
    glBindVertexArray(0);
}
