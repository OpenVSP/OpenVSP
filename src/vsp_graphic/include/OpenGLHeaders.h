//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

#ifdef WIN32
#   include <Windows.h>
#endif

#define GLEW_STATIC
#include <GL/glew.h>

#ifdef __APPLE__
#   include <OpenGL/gl.h>
#else
#  include <GL/gl.h>
#endif
