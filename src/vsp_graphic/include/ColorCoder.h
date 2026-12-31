//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

#ifndef _VSP_GRAPHIC_COLOR_CODE_GENERATOR_UTIL_H
#define _VSP_GRAPHIC_COLOR_CODE_GENERATOR_UTIL_H

#include <vector>

namespace VSPGraphic
{
/*!
* ColorCoder Class.
* This class is used to generate unique color IDs for Color Picking.
*/
class ColorCoder
{
public:
    /*!
    * Constructor.
    */
    ColorCoder();
    /*!
    * Destructor.
    */
    virtual ~ColorCoder();

public:
    /*!
    * Return the static instance of ColorCoder.
    */
    static ColorCoder & getInstance()
    {
        static ColorCoder instance;
        return instance;
    }

public:
    /*!
    * Generate a block of unique color IDs.
    * size - number of color IDs.
    * start_out - block's starting ID out.
    * end_out - block's ending ID out.
    * block_out - byte array for color IDs.  Use this with Color Buffer.
    */
    void genCodeBlock( int size, unsigned int * start_out, unsigned int * end_out, unsigned char * block_out );
    /*!
    * Free a block of unique color IDs.  The freed IDs will be recycled.
    */
    void freeCodeBlock( unsigned int start, unsigned int end );

private:
    struct _freeblock
    {
        unsigned int start;
        int end;
    };
    std::vector<_freeblock> _freelist;
};

// ColorCoder Singleton
#define ColorCoderSingle ColorCoder::getInstance()

}
#endif
