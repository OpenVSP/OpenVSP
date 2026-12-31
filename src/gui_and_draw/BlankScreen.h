//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

#if !defined(BLANKSCREEN__INCLUDED_)
#define BLANKSCREEN__INCLUDED_

#include "ScreenBase.h"

#include <FL/Fl.H>

class BlankScreen : public GeomScreen
{
public:
    BlankScreen( ScreenMgr* mgr );
    virtual ~BlankScreen()                          {}

    virtual void Show();
    virtual bool Update();

    virtual void CallBack( Fl_Widget *w );

protected:

};


#endif // !defined(BLANKSCREEN__INCLUDED_)
