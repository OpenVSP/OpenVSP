//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

#include "ColorBuffer.h"
#include "OpenGLHeaders.h"

#define COLOR_SIZE      4       // r, g, b, a

namespace VSPGraphic
{
ColorBuffer::ColorBuffer( unsigned int t ) : VBO( GL_ARRAY_BUFFER )
{
    _type = t;
}
ColorBuffer::~ColorBuffer()
{
}

void ColorBuffer::bind()
{
    // Bind Color Buffer
    VBO::bind();
    glColorPointer( COLOR_SIZE, _type, 0, ( void * )0 );
    VBO::unbind();

    // Enable Color Buffer
    glEnableClientState( GL_COLOR_ARRAY );
}

void ColorBuffer::unbind()
{
    // Disable Color Buffer
    glDisableClientState( GL_COLOR_ARRAY );
}
}
