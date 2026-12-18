#include "glsl_es.h"
#include <cctype>
#include <cstring>
#include <map>
#include <set>

bool ConvertGLSLToES300(const char *source, bool vertexShader, std::string &output, std::string &error)
{
    std::map<std::string, std::string> names = {
        {"attribute", "in"}, {"varying", vertexShader ? "out" : "in"},
        {"gl_FrontColor", "p2Color"}, {"gl_FrontSecondaryColor", "p2SecondaryColor"},
        {"gl_Color", vertexShader ? "p2InputColor" : "p2Color"},
        {"gl_SecondaryColor", vertexShader ? "p2InputSecondaryColor" : "p2SecondaryColor"},
        {"gl_Vertex", "p2Vertex"}, {"gl_Normal", "p2Normal"},
        {"gl_FogFragCoord", "p2FogCoord"}, {"gl_FragData", "p2FragData"},
        {"texture2D", "texture"}, {"texture3D", "texture"}, {"textureCube", "texture"},
        {"texture2DProj", "textureProj"}, {"texture2DLod", "textureLod"},
        {"texture2DGradARB", "textureGrad"}, {"textureCubeGradARB", "textureGrad"},
        {"shadow2D", "p2Shadow2D"}, {"gl_ClipVertex", "p2ClipVertex"}
    };
    std::set<std::string> used;
    names["main"] = "p2ShaderMain";
    std::string body;
    for (const char *p = source; *p;)
    {
        if (p[0] == '/' && (p[1] == '/' || p[1] == '*'))
        {
            const char *end = p[1] == '/' ? std::strchr(p, '\n') : std::strstr(p + 2, "*/");
            if (!end) { body += p; break; }
            end += p[1] == '/' ? 1 : 2;
            body.append(p, end - p); p = end; continue;
        }
        if (std::isalpha(static_cast<unsigned char>(*p)) || *p == '_')
        {
            const char *start = p++;
            while (std::isalnum(static_cast<unsigned char>(*p)) || *p == '_') ++p;
            const std::string token(start, p - start);
            if (token == "shadow2DLod" || token == "gl_BackColor")
            {
                error = "Unsupported GLES shader operation: " + token;
                output.clear(); return false;
            }
            const auto mapped = names.find(token);
            if (mapped != names.end()) { body += mapped->second; used.insert(mapped->second); }
            else body += token;
        }
        else body += *p++;
    }
    const auto line = body.find('\n');
    if (body.compare(0, 8, "#version") != 0 || line == std::string::npos)
    {
        error = "Missing GLSL version directive"; output.clear(); return false;
    }
    body.erase(0, line + 1);
    output = "#version 300 es\nprecision highp float;\nprecision highp int;\n"
        "precision highp sampler2D;\nprecision highp samplerCube;\n"
        "precision highp sampler3D;\nprecision highp sampler2DShadow;\n";
    const char *direction = vertexShader ? "out " : "in ";
    for (const char *name : { "p2Color", "p2SecondaryColor", "p2FogCoord" })
        if (used.count(name)) output += std::string(direction) + (std::strcmp(name, "p2FogCoord") == 0 ? "float " : "vec4 ") + name + ";\n";
    for (const char *name : { "p2InputColor", "p2InputSecondaryColor", "p2Vertex", "p2Normal" })
        if (used.count(name)) output += std::string("in ") + (std::strcmp(name, "p2Normal") == 0 ? "vec3 " : "vec4 ") + name + ";\n";
    if (used.count("p2FragData")) output += "layout(location = 0) out vec4 p2FragData[4];\n";
    if (used.count("p2Shadow2D")) output += "vec4 p2Shadow2D(sampler2DShadow s, vec3 uv) { return vec4(texture(s, uv)); }\n";
    if (vertexShader)
    {
        output += "out highp vec2 p2ClipDistance;\nuniform vec4 p2ClipPlanes[2];\n";
        if (used.count("p2ClipVertex"))
            output += "vec4 p2ClipVertex;\n";
    }
    else output += "in highp vec2 p2ClipDistance;\nuniform bvec2 p2ClipEnabled;\n"
        "void p2ClipFragment() { if (any(bvec2(p2ClipEnabled.x && p2ClipDistance.x < 0.0, "
        "p2ClipEnabled.y && p2ClipDistance.y < 0.0))) discard; }\n";
    output += body;
    if (vertexShader)
    {
        output += "void main() { p2ShaderMain(); ";
        output += used.count("p2ClipVertex") ?
            "p2ClipDistance = vec2(dot(p2ClipVertex,p2ClipPlanes[0]),dot(p2ClipVertex,p2ClipPlanes[1])); }\n" :
            "p2ClipDistance = vec2(dot(gl_Position,p2ClipPlanes[0]),dot(gl_Position,p2ClipPlanes[1])); }\n";
    }
    else
    {
        if (used.count("p2FragData"))
        {
            output +=
                "uniform int p2AlphaFunc;\nuniform float p2AlphaRef;\n"
                "bool p2AlphaPass(float a) {\n"
                " if (p2AlphaFunc == 0 || p2AlphaFunc == 519) return true;\n"
                " if (p2AlphaFunc == 512) return false;\n"
                " if (p2AlphaFunc == 513) return a < p2AlphaRef;\n"
                " if (p2AlphaFunc == 514) return a == p2AlphaRef;\n"
                " if (p2AlphaFunc == 515) return a <= p2AlphaRef;\n"
                " if (p2AlphaFunc == 516) return a > p2AlphaRef;\n"
                " if (p2AlphaFunc == 517) return a != p2AlphaRef;\n"
                " if (p2AlphaFunc == 518) return a >= p2AlphaRef;\n"
                " return false;\n}\n"
                "void main() { p2ClipFragment(); p2ShaderMain(); if (!p2AlphaPass(p2FragData[0].a)) discard; }\n";
        }
        else output += "void main() { p2ClipFragment(); p2ShaderMain(); }\n";
    }
    error.clear(); return true;
}
