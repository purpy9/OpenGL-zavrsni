#include "Framebuffer.h"

#include "../Engine/Logger.h"

Framebuffer::Framebuffer(unsigned int width, unsigned int height)
	: m_Width(width), m_Height(height) {
	invalidate();
}

Framebuffer::~Framebuffer() {
	glDeleteFramebuffers(1, &m_FBO);
	glDeleteTextures(1, &m_TextureColorBuffer);
	glDeleteRenderbuffers(1, &m_RBO);
}

void Framebuffer::invalidate() {
	//if we already have a framebuffer, delete it first
	if (m_FBO) {
		glDeleteFramebuffers(1, &m_FBO);
		glDeleteTextures(1, &m_TextureColorBuffer);
		glDeleteRenderbuffers(1, &m_RBO);
	}

	glGenFramebuffers(1, &m_FBO);
	glBindFramebuffer(GL_FRAMEBUFFER, m_FBO);

	//create color attachment texture
	glGenTextures(1, &m_TextureColorBuffer);
	glBindTexture(GL_TEXTURE_2D, m_TextureColorBuffer);

	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, m_Width, m_Height, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);

	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_TextureColorBuffer, 0);

	//create renderbuffer object for depth and stencil attachment
	glGenRenderbuffers(1, &m_RBO);
	glBindRenderbuffer(GL_RENDERBUFFER, m_RBO);
	glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, m_Width, m_Height);
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, m_RBO);

	if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
		MANGO_CORE_ERROR << "ERROR::FRAMEBUFFER:: Framebuffer is not complete!" << "\n";

	glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Framebuffer::resize(unsigned int width, unsigned int height) {
	if (width == 0 || height == 0 || (width == m_Width && height == m_Height)) {
		return;
	}

	m_Width = width;
	m_Height = height;
	invalidate();
}

void Framebuffer::bind() const {
	glBindFramebuffer(GL_FRAMEBUFFER, m_FBO);
	glViewport(0, 0, m_Width, m_Height);
}

void Framebuffer::unbind() const {
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

unsigned int Framebuffer::getColorAttachmentID() const {
	return m_TextureColorBuffer;
}