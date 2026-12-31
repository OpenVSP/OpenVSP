//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

#include "SelectedPnt.h"
#include "Renderable.h"
#include "OpenGLHeaders.h"
#include "gl2ps.h"

namespace VSPGraphic
{
SelectedPnt::SelectedPnt(Renderable * source, unsigned int index) : SelectedGeom(source)
{
    _index = index;
}
SelectedPnt::~SelectedPnt()
{
}

unsigned int SelectedPnt::getIndex()
{
    return _index;
}

void SelectedPnt::_predraw()
{
    glPointSize(20);
    glColor4f(1, 1, 1, 1);
    glm::vec3 selected = _rSource->getVertexVec(_index);
    glBegin(GL_POINTS);
    glVertex3f(selected[0], selected[1], selected[2]);
    glEnd();
}

void SelectedPnt::_draw()
{
    glPointSize(12);
    gl2psPointSize(12);
    glColor3f(0, 0, 1);
    glm::vec3 selected = _rSource->getVertexVec(_index);
    glBegin(GL_POINTS);
    glVertex3f(selected[0], selected[1], selected[2]);
    glEnd();
}
}

