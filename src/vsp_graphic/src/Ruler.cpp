//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

#include "Ruler.h"
#include "TextMgr.h"
#include "OpenGLHeaders.h"
#include "gl2ps.h"
#include "glm/ext.hpp"
#include "Display.h"
#include "Common.h"
#include <cmath>

namespace VSPGraphic
{
static glm::vec3 _mouseLocInWorld = glm::vec3(fNAN);
static TextMgr _textMgr = TextMgr();

Ruler::Ruler() : Marker()
{
    reset();

    _mouseLocInWorld = glm::vec3(fNAN);
}
Ruler::~Ruler()
{
}

static glm::vec3 calculateOffset( const glm::vec3 &vStart, const glm::vec3 &vEnd, const glm::vec3 &vCursor)
{
    // Project cursor vector onto ruler base vector.
    float magSq = (vEnd.x - vStart.x) * (vEnd.x - vStart.x) + 
        (vEnd.y - vStart.y) * (vEnd.y - vStart.y) + 
        (vEnd.z - vStart.z) * (vEnd.z - vStart.z);

    if(magSq)
    {
        float vDot = glm::dot(vEnd - vStart, vCursor - vStart);
        glm::vec3 vProj = vDot / magSq * (vEnd - vStart);
        glm::vec3 vProjVertex = vStart + vProj;

        return vCursor - vProjVertex;
    }
    return glm::vec3(0);
}

void Ruler::updateMouseLocation( const glm::vec3 &mouseLocInWorld)
{
    _mouseLocInWorld = mouseLocInWorld;
}

void Ruler::placeRuler( const glm::vec3 &v1 )
{
    reset();

    _v1 = v1;
}

void Ruler::placeRuler( const glm::vec3 &v1, const glm::vec3 &v2, const std::string & lbl )
{
    reset();

    _v1 = v1;
    _v2 = v2;
    _label = lbl;
}

void Ruler::placeRuler( const glm::vec3 &v1, const glm::vec3 &v2, const glm::vec3 &offset, const std::string & lbl, int dir )
{
    reset();

    _v1 = v1;
    _v2 = v2;
    _label = lbl;
    _offset = calculateOffset(_v1, _v2, offset);
    _dir = dir;
}

void Ruler::reset()
{
    _label = "Ruler";

    _v1 = glm::vec3(fNAN);
    _v2 = glm::vec3(fNAN);

    _offset = glm::vec3(fNAN);
}

void Ruler::_draw()
{
    glm::vec3 rulerStart;
    glm::vec3 rulerEnd;

    glm::vec3 textLocation = glm::vec3(0);

    glColor3f(1.0, 0.5, 0.0);
    glLineWidth(3.0f * Display::getScreenSizeDiffRatio() );
    gl2psLineWidth(3.0f * Display::getScreenSizeDiffRatio() );
    glPointSize(12);
    gl2psPointSize(12);

    // Last Stage.
    if( !glm::any(glm::isnan(_v1)) && !glm::any(glm::isnan(_v2)) && !glm::any(glm::isnan(_offset)) )
    {
        rulerStart = _v1 + _offset;
        rulerEnd = _v2 + _offset;

        if ( _dir != 3 ) // 3 means all directions.
        {
            glm::vec3 midpt = ( rulerStart + rulerEnd ) * 0.5f;

            for ( int i = 0; i < 3; i++ )
            {
                if ( i != _dir )
                {
                    rulerStart[i] = midpt[i];
                    rulerEnd[i] = midpt[i];
                }
                else
                {
                    rulerStart[i] = _v1[i];
                    rulerEnd[i] = _v2[i];
                }
            }
        }

        glBegin(GL_POINTS);
        glVertex3f(_v1[0], _v1[1], _v1[2]);
        glVertex3f(_v2[0], _v2[1], _v2[2]);
        glEnd();

        glBegin(GL_LINE_STRIP);
        glVertex3f(_v1[0], _v1[1], _v1[2]);
        glVertex3f(rulerStart.x, rulerStart.y, rulerStart.z);
        glVertex3f(rulerEnd.x, rulerEnd.y, rulerEnd.z);
        glVertex3f(_v2[0], _v2[1], _v2[2]);
        glEnd();

        textLocation = (rulerStart + rulerEnd) * 0.5f;
    }
    // Second stage of ruler.
    else if( !glm::any(glm::isnan(_v1)) && !glm::any(glm::isnan(_v2)) )
    {
        if( !glm::any(glm::isnan(_mouseLocInWorld)) )
        {
            glm::vec3 rulerOffset = calculateOffset(_v1, _v2, _mouseLocInWorld);

            rulerStart = _v1 + rulerOffset;
            rulerEnd = _v2 + rulerOffset;
        }
        else
        {
            rulerStart = _v1;
            rulerEnd = _v2;
        }

        glBegin(GL_LINE_STRIP);
        glVertex3f(_v1[0], _v1[1], _v1[2]);
        glVertex3f(rulerStart.x, rulerStart.y, rulerStart.z);
        glVertex3f(rulerEnd.x, rulerEnd.y, rulerEnd.z);
        glVertex3f(_v2[0], _v2[1], _v2[2]);
        glEnd();

        textLocation = (rulerStart + rulerEnd) * 0.5f;
    }
    // First stage of ruler.
    else if( !glm::any(glm::isnan(_v1)) && glm::any(glm::isnan(_v2)) )
    {
        glBegin(GL_LINES);
        glVertex3f(_v1[0], _v1[1], _v1[2]);
        if( !glm::any(glm::isnan(_mouseLocInWorld)) )
        {
            glVertex3f(_mouseLocInWorld.x, _mouseLocInWorld.y, _mouseLocInWorld.z);
        }
        else
        {
            glVertex3f(_v1[0], _v1[1], _v1[2]);
        }
        glEnd();

        textLocation = (_mouseLocInWorld + _v1) * 0.5f;
    }

    // Render text.
    if( !glm::any(glm::isnan(_v1)) )
    {
        GLfloat mvArray[16];
        glGetFloatv(GL_MODELVIEW_MATRIX, mvArray);
        glm::mat4 mvMat = glm::make_mat4(mvArray);

        GLfloat pArray[16];
        glGetFloatv(GL_PROJECTION_MATRIX, pArray);
        glm::mat4 pMat = glm::make_mat4(pArray);

        glm::vec4 textInNDC = glm::vec4(textLocation, 1);
        textInNDC = pMat * (mvMat * textInNDC);
        glm::mat4 textTMat = glm::translate( glm::mat4( static_cast<float>(1) ), glm::vec3(glm::vec2(textInNDC), 0));

        Color textColor = _getTextColor();

        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();

        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();
        glMultMatrixf(&textTMat[0][0]);

        glColor4f(textColor.red, textColor.green, textColor.blue, textColor.alpha);
        glDepthFunc(GL_ALWAYS);
        _textMgr.drawText(_getTextSize(), _label, 0.0f, 0.0f, 0.0f, 0.75f);
        glDepthFunc(GL_LEQUAL);

        glMatrixMode(GL_PROJECTION);
        glLoadMatrixf(&pMat[0][0]);

        glMatrixMode(GL_MODELVIEW);
        glLoadMatrixf(&mvMat[0][0]);
    }
}
}
