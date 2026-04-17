#include "Texture.h"

#include "../Engine/Logger.h"

#include "stb_image.h"

Texture::Texture(const std::string& path, TextureType type, bool generateMipmaps)
    : m_path(path), m_type(type) {

    // FIX: Set flip state immediately before this load so it can never be
    // clobbered by ImageLoader (which sets it to false) running concurrently
    // during incremental asset loading.
    stbi_set_flip_vertically_on_load(false);

    // Force 4 channels (RGBA) to completely avoid OpenGL byte-alignment skewing bugs!
    int originalChannels;
    unsigned char* data = stbi_load(path.c_str(), &m_width, &m_height, &originalChannels, 4);

    if (data) {
        m_channels = 4; // We forced it to 4
        createFromData(data, m_width, m_height, m_channels, generateMipmaps);
        stbi_image_free(data);
        MANGO_CORE_INFO << "Loaded texture: " << path << " (" << m_width << "x" << m_height << ")\n";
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
    glDeleteTextures(1, &m_textureID);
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

    // Tell OpenGL not to expect padding if we somehow get weird channel counts
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    GLenum format = GL_RGBA;
    GLenum internalFormat = GL_RGBA;

    if (channels == 4) {
        format = GL_RGBA;
    }
    else if (channels == 3) {
        format = GL_RGB;
        internalFormat = GL_RGB;
    }
    else if (channels == 1) {
        format = GL_RED;
        internalFormat = GL_RED;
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