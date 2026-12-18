#pragma once
#include <GLES3/gl3.h>

namespace portal2_android
{
inline bool PollFence(GLsync fence, bool &done)
{
    done = false;
    if (!fence) return false;
    GLenum status = glClientWaitSync(fence, GL_SYNC_FLUSH_COMMANDS_BIT, 0);
    done = status == GL_ALREADY_SIGNALED || status == GL_CONDITION_SATISFIED;
    return done || status == GL_TIMEOUT_EXPIRED;
}

inline bool WaitFence(GLsync fence)
{
    if (!fence) return false;
    for (;;)
    {
        GLenum status = glClientWaitSync(fence, GL_SYNC_FLUSH_COMMANDS_BIT, 1000000);
        if (status == GL_ALREADY_SIGNALED || status == GL_CONDITION_SATISFIED) return true;
        if (status != GL_TIMEOUT_EXPIRED) return false;
    }
}
}
