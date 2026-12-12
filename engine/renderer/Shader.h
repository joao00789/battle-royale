#pragma once
#include <GLES3/gl3.h>

namespace br {

class Shader {
public:
    bool build(const char* vertexSrc, const char* fragmentSrc);
    void use() const { glUseProgram(program_); }
    GLint uniform(const char* name) const { return glGetUniformLocation(program_, name); }
    void destroy();

private:
    GLuint program_ = 0;
};

}  // namespace br
