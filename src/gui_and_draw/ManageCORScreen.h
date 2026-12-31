//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

#ifndef _VSP_GUI_COR_MANAGER_SCREEN_H
#define _VSP_GUI_COR_MANAGER_SCREEN_H

#include "ScreenBase.h"
#include "DrawObj.h"
#include <string>
#include <vector>

/*!
* Center of Rotation Screen.  This is a hidden screen, in another 
* word, user can not interact with this screen.  It's used to 
* provide backend functionalities for change center of rotation.
*/
class ManageCORScreen : public VspScreen
{
public:
    ManageCORScreen( ScreenMgr * mgr );
    virtual ~ManageCORScreen();

public:
    virtual void Show();
    virtual bool IsShown();
    virtual void Hide();
    virtual bool Update();

    void CallBack(Fl_Widget * w);
    static void staticScreenCB(Fl_Widget * w, void * data)
    {
        static_cast< ManageCORScreen* >(data)->CallBack(w);
    }

public:
    void LoadDrawObjs(vector< DrawObj* > & draw_obj_vec);

public:
    /*!
    * Enable selection.
    */
    void EnableCORSelection();

    void EnableVNSelection();
    /*!
    * Set value.
    */
    void Set();

public:
    virtual std::string getFeedbackGroupName();

private:
    std::vector< DrawObj > m_PickList;
    bool m_CORSelectionFlag;
    bool m_VNSelectionFlag;
};
#endif