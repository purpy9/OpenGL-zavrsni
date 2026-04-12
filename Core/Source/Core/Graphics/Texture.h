#ifndef TEXTURE_H
#define TEXTURE_H

#include <glad/glad.h>
#include <string>
#include <memory>

enum class TextureType {
    Albedo,
    Normal,
    Metallic,
    Roughness,
    AO,
    Emissive,
    Unknown
};

enum class TextureFilter {
    Nearest = GL_NEAREST,
    Linear = GL_LINEAR,
    NearestMipmapNearest = GL_NEAREST_MIPMAP_NEAREST,
    LinearMipmapLinear = GL_LINEAR_MIPMAP_LINEAR
};

enum class TextureWrap {
    Repeat = GL_REPEAT,
    MirroredRepeat = GL_MIRRORED_REPEAT,
    ClampToEdge = GL_CLAMP_TO_EDGE,
    ClampToBorder = GL_CLAMP_TO_BORDER
};

class Texture {
public:
    Texture(const std::string& path,
        TextureType type = TextureType::Albedo,
        bool generateMipmaps = true);

    // Create from raw data
    Texture(unsigned char* data,
        int width,
        int height,
        int channels,
        const std::string& path,
        TextureType type = TextureType::Albedo,
        bool generateMipmaps = true);

    ~Texture();

    // Disable copying
    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;

    // Enable moving
    Texture(Texture&& other) noexcept;
    Texture& operator=(Texture&& other) noexcept;

    void Bind(unsigned int slot = 0) const;
    void Unbind() const;

    GLuint GetID() const { return m_textureID; }
    const std::string& GetPath() const { return m_path; }
    TextureType GetType() const { return m_type; }
    int GetWidth() const { return m_width; }
    int GetHeight() const { return m_height; }

    void SetFilter(TextureFilter min, TextureFilter mag);
    void SetWrap(TextureWrap wrapS, TextureWrap wrapT);

private:
    GLuint m_textureID = 0;
    std::string m_path;
    TextureType m_type;
    int m_width = 0;
    int m_height = 0;
    int m_channels = 0;

    void createFromData(unsigned char* data, int width, int height, int channels, bool generateMipmaps);
};

#endif // TEXTURE_H