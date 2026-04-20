#ifndef FRAMEBUFFER_H
#define FRAMEBUFFER_H

#include <glad/glad.h>

class Framebuffer
{
public:
	Framebuffer(unsigned int width, unsigned int height);		//constructor: generates framebuffer
	~Framebuffer();												//destructor: cleans up OpenGL objects

	Framebuffer(const Framebuffer&) = delete;					//deleting copy constructors to prevent accidental copying
	Framebuffer& operator=(const Framebuffer&) = delete;

	void resize(unsigned int width, unsigned int height);		//resizes framebuffer and its attachments

	void bind() const;											//binds the framebuffer for rendering
	void unbind() const;										//unbinds the framebuffer, returning to the default

	unsigned int getColorAttachmentID() const;					//gets the ID of the color texture attachment

	unsigned int getWidth() const { return m_Width; }
	unsigned int getHeight() const { return m_Height; }


private:
	unsigned int m_FBO = 0;
	unsigned int m_TextureColorBuffer = 0;
	unsigned int m_RBO = 0;
	unsigned int m_Width, m_Height = 0;

	void invalidate();											//internal function to create/recreate attachments
};

#endif