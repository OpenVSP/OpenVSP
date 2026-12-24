//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// VspSidePanel.cpp: the Geom Browser's place at the right of the 3D view, over it or beside it, with a tab that brings
// it back
//
//////////////////////////////////////////////////////////////////////

#include "VspSidePanel.h"
#include "ScreenBase.h"
#include "ScreenMgr.h"

#include <FL/Fl.H>
#include <FL/Fl_Preferences.H>

#include <algorithm>

//==== Side Panel ====//
VspSidePanel::VspSidePanel( VspCaptiveLayer* layer ) : Fl_Double_Window( layer->x() + layer->w() - 100, layer->y(), 100, layer->h() )
{
    m_Layer = layer;
    m_Shown = -1;
    m_LastShown = -1;
    m_InPlace = false;
    m_Docked = false;
    m_Sizing = false;
    m_GeomFollows = false;
    m_GripCursor = false;
    m_StartMX = 0;
    m_StartW = 0;

    Fl_Preferences prefs( Fl_Preferences::USER, "openvsp.org", "VSP" );
    Fl_Preferences app( prefs, "Application" );
    app.get( "Geom_Browser_Width", m_Width, 0 );

    box( FL_UP_BOX );
    end();
    // The window held is placed here, not by FLTK's resizing
    resizable( nullptr );

    // Below the frames, which are added after it; hidden until a screen is shown in it
    layer->insert( *this, 0 );
    hide();

    m_Tab = new VspSideTab( this );
    layer->insert( *m_Tab, 1 );
    m_Tab->hide();

    Place();
}

VspSidePanel::~VspSidePanel()
{
    for ( int i = 0; i < ( int )m_Screens.size(); i++ )
    {
        Fl_Window* body = m_Screens[i]->GetFlWindow();
        if ( body && body->parent() == this )
        {
            remove( body );
        }
    }
}

int VspSidePanel::IndexOf( VspScreen* screen )
{
    for ( int i = 0; i < ( int )m_Screens.size(); i++ )
    {
        if ( m_Screens[i] == screen )
        {
            return i;
        }
    }
    return -1;
}

void VspSidePanel::TakeScreen( VspScreen* screen )
{
    if ( !screen || !screen->GetFlWindow() || IndexOf( screen ) >= 0 )
    {
        return;
    }
    Fl_Window* body = screen->GetFlWindow();

    m_BodyBorders.push_back( body->border() != 0 );
    m_BodyWidths.push_back( body->w() );
    m_BodyHeights.push_back( body->h() );
    m_Screens.push_back( screen );

    // A close button at the right of the screen's title, as the panel is closed as a window is
    Fl_Group* cur = Fl_Group::current();
    Fl_Group::current( nullptr );
    Fl_Button* close = new Fl_Button( body->w() - CLOSE_W - 2, 2, CLOSE_W, CLOSE_W, "@1+" );
    Fl_Group::current( cur );
    close->box( FL_THIN_UP_BOX );
    close->labelsize( 10 );
    close->labelcolor( FL_DARK3 );
    close->visible_focus( 0 );
    close->tooltip( "Hide the Geom Browser" );
    close->callback( CloseCB, this );
    body->add( close );
    m_CloseButtons.push_back( close );
    screen->SetTitleReserve( CLOSE_W + 4 );

    body->hide();
    body->clear_modal_states();
    body->position( GRIP, EDGE );
    add( body );
    body->hide();
}

void VspSidePanel::ReleaseScreen( VspScreen* screen )
{
    int i = IndexOf( screen );
    if ( i < 0 )
    {
        return;
    }

    // Placed on the screen where it was shown in the panel, at its own size
    Fl_Window* body = screen->GetFlWindow();
    Fl_Window* top = window();
    int rx = body->x();
    int ry = body->y();
    if ( top )
    {
        rx += top->x() + x();
        ry += top->y() + y();
    }

    HideScreen( screen );
    remove( body );
    body->remove( m_CloseButtons[i] );
    Fl::delete_widget( m_CloseButtons[i] );
    // Hiding leaves the window marked visible, which FLTK takes a window of its own to be only once shown
    body->clear_visible();
    body->border( m_BodyBorders[i] );
    body->resize( rx, ry, m_BodyWidths[i], m_BodyHeights[i] );
    screen->SetTitleReserve( 0 );

    Forget( i );
}

void VspSidePanel::ForgetScreen( VspScreen* screen )
{
    int i = IndexOf( screen );
    if ( i < 0 )
    {
        return;
    }
    Fl_Window* body = screen->GetFlWindow();
    if ( body && body->parent() == this )
    {
        remove( body );
    }
    Forget( i );
}

void VspSidePanel::Forget( int i )
{
    m_Screens.erase( m_Screens.begin() + i );
    m_BodyBorders.erase( m_BodyBorders.begin() + i );
    m_BodyWidths.erase( m_BodyWidths.begin() + i );
    m_BodyHeights.erase( m_BodyHeights.begin() + i );
    m_CloseButtons.erase( m_CloseButtons.begin() + i );
    if ( m_Shown == i )
    {
        m_Shown = -1;
    }
    else if ( m_Shown > i )
    {
        m_Shown--;
    }
    if ( m_LastShown == i )
    {
        m_LastShown = -1;
    }
    else if ( m_LastShown > i )
    {
        m_LastShown--;
    }
}

void VspSidePanel::ShowScreen( VspScreen* screen )
{
    int i = IndexOf( screen );
    if ( i < 0 )
    {
        return;
    }

    // One screen at a time
    for ( int j = 0; j < ( int )m_Screens.size(); j++ )
    {
        if ( j != i )
        {
            m_Screens[j]->GetFlWindow()->hide();
        }
    }

    m_Shown = i;
    m_LastShown = i;
    Place();

    Fl_Window* body = screen->GetFlWindow();
    show();
    body->show();
    CaptiveShowSubwindows( body );
    m_Layer->Restack();
}

void VspSidePanel::HideScreen( VspScreen* screen )
{
    int i = IndexOf( screen );
    if ( i < 0 )
    {
        return;
    }

    screen->GetFlWindow()->hide();
    if ( m_Shown == i )
    {
        m_Shown = -1;
        hide();
        Place();
    }
}

bool VspSidePanel::ScreenShown( VspScreen* screen )
{
    int i = IndexOf( screen );
    return i >= 0 && i == m_Shown && shown() && visible();
}

void VspSidePanel::Toggle()
{
    if ( m_Shown >= 0 )
    {
        m_Screens[m_Shown]->Hide();
        return;
    }

    // The screen shown last, else the first that shows, as a screen turned off does not
    if ( m_LastShown >= 0 )
    {
        m_Screens[m_LastShown]->Show();
    }
    for ( int i = 0; i < ( int )m_Screens.size() && m_Shown < 0; i++ )
    {
        m_Screens[i]->Show();
    }
}

int VspSidePanel::CurrentIndex()
{
    if ( m_Shown >= 0 )
    {
        return m_Shown;
    }
    if ( m_LastShown < 0 && !m_Screens.empty() )
    {
        return 0;
    }
    return m_LastShown;
}

int VspSidePanel::PanelWidth()
{
    int i = CurrentIndex();
    if ( i < 0 )
    {
        return 0;
    }
    return OuterW( BodyWidth( i ) );
}

int VspSidePanel::BodyWidth( int i )
{
    int minw, minh, maxw, maxh;
    m_Screens[i]->GetFlWindow()->get_size_range( &minw, &minh, &maxw, &maxh );
    int w = m_Width;
    if ( w <= 0 )
    {
        w = m_BodyWidths[i];
    }
    w = std::min( w, m_Layer->w() - MIN_VIEW - OuterW( 0 ) );
    return std::max( w, minw );
}

void VspSidePanel::Place()
{
    if ( m_InPlace )
    {
        return;
    }
    m_InPlace = true;

    int lx = m_Layer->x();
    int ly = m_Layer->y();
    int lw = m_Layer->w();
    int lh = m_Layer->h();

    int i = CurrentIndex();
    int pw = 0;
    if ( i >= 0 )
    {
        // The full height of the view, as wide as it was dragged
        Fl_Window* body = m_Screens[i]->GetFlWindow();
        int bw = BodyWidth( i );
        pw = OuterW( bw );
        resize( lx + lw - pw, ly, pw, lh );
        int bh = lh - 2 * EDGE;
        if ( body->x() != GRIP || body->y() != EDGE || body->w() != bw || body->h() != bh )
        {
            body->resize( GRIP, EDGE, bw, bh );
            // FLTK stretches the title and its buttons with the window, so they are laid out again
            m_Screens[i]->SetTitleReserve( CLOSE_W + 4 );
        }
        m_CloseButtons[i]->resize( body->w() - CLOSE_W - 2, 2, CLOSE_W, CLOSE_W );
    }

    // Docked and shown, the panel takes its width from the view
    if ( m_Docked && m_Shown >= 0 )
    {
        m_Layer->SetViewRight( pw );
    }
    else
    {
        m_Layer->SetViewRight( 0 );
    }

    // The tab, at the top of the view's right edge, is there while the panel is hidden
    m_Tab->position( lx + lw - VspSideTab::W, ly + VspSideTab::TOP );
    Fl_Window* top = m_Layer->window();
    if ( m_Shown >= 0 )
    {
        m_Tab->hide();
    }
    else if ( top && top->shown() && !m_Tab->visible() )
    {
        m_Tab->show();
        m_Layer->Restack();
    }

    m_InPlace = false;
}

void VspSidePanel::SetDocked( bool docked )
{
    m_Docked = docked;
    Place();
}

void VspSidePanel::BodyResized()
{
    Place();
}

void VspSidePanel::SetGripCursor( bool on )
{
    if ( on == m_GripCursor )
    {
        return;
    }
    m_GripCursor = on;
    if ( on )
    {
        cursor( FL_CURSOR_WE );
    }
    else
    {
        cursor( FL_CURSOR_DEFAULT );
    }
}

// The left edge is dragged to size the panel.  Geom screens at their place against the panel go along with the edge;
// moved away from it, they stay where they are.
int VspSidePanel::handle( int event )
{
    bool on_grip = Fl::event_x() >= 0 && Fl::event_x() < GRIP;

    switch ( event )
    {
        case FL_PUSH:
        {
            if ( m_Shown < 0 || !on_grip || Fl::event_button() != FL_LEFT_MOUSE )
            {
                break;
            }
            m_Sizing = true;
            m_GeomFollows = m_Screens[m_Shown]->GetScreenMgr()->GeomScreensByBrowser();
            m_StartMX = Fl::event_x_root();
            m_StartW = m_Screens[m_Shown]->GetFlWindow()->w();
            return 1;
        }
        case FL_DRAG:
        {
            if ( !m_Sizing || m_Shown < 0 )
            {
                break;
            }
            m_Width = std::max( 1, m_StartW + m_StartMX - Fl::event_x_root() );
            // Kept to the width taken, so the edge is where it was left when the main window is next sized
            m_Width = BodyWidth( m_Shown );
            if ( m_Width != m_Screens[m_Shown]->GetFlWindow()->w() )
            {
                Place();
                m_Layer->window()->redraw();
                if ( m_GeomFollows )
                {
                    m_Screens[m_Shown]->GetScreenMgr()->PlaceGeomScreensByBrowser();
                }
            }
            return 1;
        }
        case FL_RELEASE:
        {
            if ( !m_Sizing )
            {
                break;
            }
            m_Sizing = false;
            SetGripCursor( on_grip );
            Fl_Preferences prefs( Fl_Preferences::USER, "openvsp.org", "VSP" );
            Fl_Preferences app( prefs, "Application" );
            app.set( "Geom_Browser_Width", m_Width );
            prefs.flush();
            return 1;
        }
        case FL_ENTER:
        case FL_MOVE:
        {
            SetGripCursor( on_grip );
            break;
        }
        case FL_LEAVE:
        {
            SetGripCursor( false );
            break;
        }
        default:
            break;
    }
    return Fl_Double_Window::handle( event );
}

void VspSidePanel::CloseCB( Fl_Widget* w, void* data )
{
    VspSidePanel* panel = ( VspSidePanel* ) data;
    panel->Toggle();
}

//==== Side Tab ====//
VspSideTab::VspSideTab( VspSidePanel* panel ) : Fl_Double_Window( 0, 0, W, H )
{
    m_Panel = panel;

    box( FL_NO_BOX );
    m_Button = new Fl_Button( 0, 0, W, H, "@<" );
    m_Button->box( FL_UP_BOX );
    m_Button->labelsize( 10 );
    m_Button->labelcolor( FL_DARK3 );
    m_Button->visible_focus( 0 );
    m_Button->tooltip( "Show the Geom Browser" );
    m_Button->callback( PressCB, this );
    end();
    resizable( nullptr );
}

void VspSideTab::PressCB( Fl_Widget* w, void* data )
{
    VspSideTab* tab = ( VspSideTab* ) data;
    tab->m_Panel->Toggle();
}
