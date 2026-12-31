//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

#include "Selectable.h"

namespace VSPGraphic
{
Selectable::Selectable() : SceneObject()
{
    _groupName = "";
}
Selectable::~Selectable()
{
}

void Selectable::setGroup( const std::string &group)
{
    _groupName = group;
}

std::string Selectable::getGroup()
{
    return _groupName;
}
}
