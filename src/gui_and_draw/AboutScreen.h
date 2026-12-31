//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// AboutScreen.h: Version, copyright and license information
//
//////////////////////////////////////////////////////////////////////

#if !defined(ABOUTSCREEN__INCLUDED_)
#define ABOUTSCREEN__INCLUDED_

#include "ScreenBase.h"
#include "GuiDevice.h"
#include "GroupLayout.h"

#include <FL/Fl_Help_View.H>

class AboutScreen : public BasicScreen
{
public:
    AboutScreen( ScreenMgr* mgr );
    virtual ~AboutScreen() = default;

    virtual void Show();
    virtual bool Update();

protected:

    GroupLayout m_MainLayout;

    Fl_Help_View* m_HelpView;
};

#endif
