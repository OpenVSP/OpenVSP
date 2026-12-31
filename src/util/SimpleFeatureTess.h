//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

#ifndef SIMPLEFEATURETESS_H
#define SIMPLEFEATURETESS_H

#include <vector>
using std::vector;

#include "Vec3d.h"
#include "Matrix4d.h"

class SimpleFeatureTess
{
public:
    SimpleFeatureTess();
    // Destructor and copy/move operations are intentionally left implicit so vector<SimpleFeatureTess>
    // can move elements instead of deep-copying them.

    bool GetFlipNormal() const { return m_FlipNormal; }
    void FlipNormal() { m_FlipNormal = !m_FlipNormal; }
    void ResetFlipNormal( ) { m_FlipNormal = false; }

    void Transform( const Matrix4d & mat );

    bool m_FlipNormal;

    vector < vector < vec3d > > m_ptline;
};

#endif // SIMPLEFEATURETESS_H
