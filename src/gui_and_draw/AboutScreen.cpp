//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// AboutScreen.cpp: Version, copyright and license information
//
//////////////////////////////////////////////////////////////////////

#include "AboutScreen.h"
#include "AboutText.h"
#include "ScreenMgr.h"

AboutScreen::AboutScreen( ScreenMgr* mgr ) : BasicScreen( mgr, 640, 600, "About OpenVSP" )
{
    int border = 5;

    m_MainLayout.SetGroupAndScreen( m_FLTK_Window, this );
    m_FLTK_Window->resizable( m_MainLayout.GetGroup() );

    m_MainLayout.ForceNewLine();
    m_MainLayout.AddX( border );
    m_MainLayout.AddY( border );

    GroupLayout text_layout;
    m_MainLayout.AddSubGroupLayout( text_layout, m_MainLayout.GetW() - 2 * border, m_MainLayout.GetRemainY() - border );
    m_MainLayout.GetGroup()->resizable( text_layout.GetGroup() );

    // It opens a web link in the system's browser.
    m_HelpView = text_layout.AddFlHelpView( text_layout.GetRemainY() );
    m_HelpView->textfont( FL_HELVETICA );
    m_HelpView->textsize( 13 );
    text_layout.GetGroup()->resizable( m_HelpView );

    m_HelpView->value( ABOUT_TEXT );
}

void AboutScreen::Show()
{
    Update();
    BasicScreen::Show();
}

bool AboutScreen::Update()
{
    BasicScreen::Update();
    return true;
}
