//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// Screen and edit user parms
// J.R Gloudemans
//
//////////////////////////////////////////////////////////////////////

#if !defined(VSPTYPEUSERPARMSCREEN__INCLUDED_)
#define VSPTYPEUSERPARMSCREEN__INCLUDED_

#include "ScreenBase.h"
#include "GuiDevice.h"
#include "GroupLayout.h"
#include <string>
#include <vector>

#include <FL/Fl.H>

using std::string;
using std::vector;

class UserParmScreen : public TabScreen
{
public:
    UserParmScreen( ScreenMgr* mgr );
    virtual ~UserParmScreen()                         {}
    void Show();
    void Hide();
    bool Update();

    void CallBack( Fl_Widget *w );
    static void staticScreenCB( Fl_Widget *w, void* data )
    {
        ( ( UserParmScreen* )data )->CallBack( w );
    }

    void ResizeCallBack( Fl_Widget *w );
    static void staticResizeCB( Fl_Widget *w, void* data )
    {
        static_cast< UserParmScreen* >( data )->ResizeCallBack( w );
    }

    void GuiDeviceCallBack( GuiDevice* gui_device );

protected:

    GroupLayout m_PredefGroup;
    GroupLayout m_PredefResizeGroup;
    GroupLayout m_CreateGroup;
    Choice m_ParmTypeChoice;

    TriggerButton m_CreateParm;
    TriggerButton m_DeleteParm;
    TriggerButton m_DeleteAllParm;

    StringOutput m_EditParmTypeOutput;
    StringInput m_EditParmNameInput;
    StringInput m_EditParmGroupInput;
    StringInput m_EditParmDescInput;
    StringInput m_EditParmMinInput;
    StringInput m_EditParmMaxInput;

    VspBrowser* m_UserDefinedBrowser;

    GroupLayout m_AdjustLayout;
    Fl_Scroll* m_AdjustScroll;

    vector< SliderAdjRangeInput > m_PredefSliderVec;
    vector < SliderAdjRangeInput > m_ParmSliderVec;
 
    vector< string > m_UserParmBrowserVec;

    string m_NameText;
    string m_GroupText;
    string m_DescText;

    vector < int > m_UserBrowserVec;
    string m_TrackParmID; // parm to scroll into view after a delete or rename

    int m_NumParmsLast;
    void RebuildAdjustGroup();

};


#endif
