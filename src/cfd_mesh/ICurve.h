//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

//////////////////////////////////////////////////////////////////////
// ICurve.h
// J.R Gloudemans
//////////////////////////////////////////////////////////////////////

#if !defined(ICURVE_ICURVE__INCLUDED_)
#define ICURVE_ICURVE__INCLUDED_

#include "Surf.h"
#include "BezierCurve.h"

#include "Vec2d.h"
#include "Vec3d.h"

#include "BndBox.h"

#include <cassert>

#include <vector>
#include <list>
#include <cstdio>
using namespace std;

class ISegChain;
class SharedPnt;
class ISeg;


//////////////////////////////////////////////////////////////////////
class ICurve
{
public:

    ICurve();
    virtual ~ICurve();

    bool Match( SCurve* crv_A, SCurve* crv_B );

    // The same, given the two curves already in xyz.  Matching is quadratic in the number of
    // border curves and the conversion is the expensive part, so the caller converts each
    // curve once and hands it in rather than having it done again for every partner.
    // Where geomtol is positive, two curves match where they lie along each other to within it,
    // whatever their control points.
    bool Match( SCurve* crv_A, SCurve* crv_B, const Bezier_curve &xyzcrvA, const Bezier_curve &xyzcrvB, double geomtol );
    void BorderTesselate( );
    static void PlaneBorderTesselate( SCurve* sca, SCurve* scb );
    void SetACurve( SCurve* crv_A )
    {
        m_SCurve_A = crv_A;
    }
    void SetBCurve( SCurve* crv_B )
    {
        m_SCurve_B = crv_B;
    }


    void DebugEdgeMatching( FILE* fp );


    SCurve* m_SCurve_A;
    SCurve* m_SCurve_B;
    bool m_PlaneBorderIntersectFlag;

    // Matched by where the two curves lie rather than by their control points
    bool m_GeomMatchFlag;


protected:



};


#endif
