//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

#ifndef _VSP_GRAPHIC_MULTI_IMAGE_LOADER_H
#define _VSP_GRAPHIC_MULTI_IMAGE_LOADER_H

#include <string>

#include "ImageLoader.h"

namespace VSPGraphic
{
class MultiImageLoader : public ImageLoader
{
public:
    MultiImageLoader();
    virtual ~MultiImageLoader();

public:
    ImageData load( std::string fileName );
    virtual bool acceptExt( std::string e );
};
}
#endif
