#include "Texture.h"

#include "../Engine/Logger.h"

#include "stb_image.h"

Texture::Texture(const std::string& path, TextureType type, bool generateMipmaps)
    : m_path(path), m_type(type) {

    stbi_set_flip_vertically_on_load(true);
    unsigned char* data = stbi_load(path.c_str(), &m_width, &m_height, &m_channels, 0);

    if (data) {
        createFromData(data, m_width, m_height, m_channels, generateMipmaps);
        stbi_image_free(data);
        MANGO_CORE_INFO << "Loaded texture: " << path << " (" << m_width << "x" << m_height << ", " << m_channels << " channels)" << "\n";
    }
    else {
        MANGO_CORE_ERROR << "Failed to load texture: " << path << " - " << stbi_failure_reason() << "\n";
    }
}

Texture::Texture(unsigned char* data, int width, int height, int channels,
    const std::string& path, TextureType type, bool generateMipmaps)
    : m_path(path), m_type(type), m_width(width), m_height(height), m_channels(channels) {

    if (data) {
        createFromData(data, width, height, channels, generateMipmaps);
    }
}

Texture::~Texture() {
    if (m_textureID) {
        glDeleteTextures(1, &m_textureID);
    }
}

Texture::Texture(Texture&& other) noexcept
    : m_textureID(other.m_textureID)
    , m_path(std::move(other.m_path))
    , m_type(other.m_type)
    , m_width(other.m_width)
    , m_height(other.m_height)
    , m_channels(other.m_channels) {
    other.m_textureID = 0;
}

Texture& Texture::operator=(Texture&& other) noexcept {
    if (this != &other) {
        if (m_textureID) {
            glDeleteTextures(1, &m_textureID);
        }

        m_textureID = other.m_textureID;
        m_path = std::move(other.m_path);
        m_type = other.m_type;
        m_width = other.m_width;
        m_height = other.m_height;
        m_channels = other.m_channels;

        other.m_textureID = 0;
    }
    return *this;
}

void Texture::createFromData(unsigned char* data, int width, int height, int channels, bool generateMipmaps) {
    glGenTextures(1, &m_textureID);
    glBindTexture(GL_TEXTURE_2D, m_textureID);

    // Determine format
    GLenum format = GL_RGB;
    GLenum internalFormat = GL_RGB;

    switch (channels) {
    case 1:
        format = GL_RED;
        internalFormat = GL_RED;
        break;
    case 2:
        format = GL_RG;
        internalFormat = GL_RG;
        break;
    case 3:
        format = GL_RGB;
        internalFormat = GL_SRGB; // sRGB for albedo textures
        break;
    case 4:
        format = GL_RGBA;
        internalFormat = GL_SRGB_ALPHA;
        break;
    }

    // Linear space for non-albedo textures
    if (m_type != TextureType::Albedo && m_type != TextureType::Emissive) {
        internalFormat = format;
    }

    glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, width, height, 0, format, GL_UNSIGNED_BYTE, data);

    if (generateMipmaps) {
        glGenerateMipmap(GL_TEXTURE_2D);
        SetFilter(TextureFilter::LinearMipmapLinear, TextureFilter::Linear);
    }
    else {
        SetFilter(TextureFilter::Linear, TextureFilter::Linear);
    }

    SetWrap(TextureWrap::Repeat, TextureWrap::Repeat);

    glBindTexture(GL_TEXTURE_2D, 0);
}

void Texture::Bind(unsigned int slot) const {
    glActiveTexture(GL_TEXTURE0 + slot);
    glBindTexture(GL_TEXTURE_2D, m_textureID);
}

void Texture::Unbind() const {
    glBindTexture(GL_TEXTURE_2D, 0);
}

void Texture::SetFilter(TextureFilter min, TextureFilter mag) {
    glBindTexture(GL_TEXTURE_2D, m_textureID);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, static_cast<GLint>(min));
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, static_cast<GLint>(mag));
    glBindTexture(GL_TEXTURE_2D, 0);
}

void Texture::SetWrap(TextureWrap wrapS, TextureWrap wrapT) {
    glBindTexture(GL_TEXTURE_2D, m_textureID);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, static_cast<GLint>(wrapS));
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, static_cast<GLint>(wrapT));
    glBindTexture(GL_TEXTURE_2D, 0);
}