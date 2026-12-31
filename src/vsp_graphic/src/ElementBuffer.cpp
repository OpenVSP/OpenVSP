//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

#include "ElementBuffer.h"
#include "OpenGLHeaders.h"

namespace VSPGraphic
{
ElementBuffer::ElementBuffer() : VBO( GL_ELEMENT_ARRAY_BUFFER )
{
}
ElementBuffer::~ElementBuffer()
{
}

unsigned int ElementBuffer::getElemSize()
{
    return _getDataSize() / sizeof( unsigned int );
}
}
