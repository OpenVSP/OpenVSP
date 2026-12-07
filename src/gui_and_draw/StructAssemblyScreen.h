//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// StructAssemblyScreen.h:
// Rob McDonald
//////////////////////////////////////////////////////////////////////

#if !defined(VSP_STRUCTASSEMBLYSCREEN_H_INCLUDED_)
#define VSP_STRUCTASSEMBLYSCREEN_H_INCLUDED_

#include "ScreenBase.h"
#include "GuiDevice.h"
#include "Vehicle.h"
#include "ScreenMgr.h"
#include "FeaStructure.h"
#include "ProcessUtil.h"
#include "MainVSPScreen.h"
#include "MainGLWindow.h"
#include "GroupLayout.h"
#include <string>
#include <utility>
#include <vector>

using namespace std;

class StructAssemblyScreen;

typedef std::pair< StructAssemblyScreen*, vector<string> > batchmeshpair;

class StructAssemblyScreen : public TabScreen
{
public:
    StructAssemblyScreen( ScreenMgr* mgr );
    virtual ~StructAssemblyScreen();

    virtual void Show();
    virtual void LaunchBatchFEAMesh( const vector < string > &idvec );

    virtual void GuiDeviceCallBack( GuiDevice* device );

    virtual void CallBack( Fl_Widget* w );
    virtual void CloseCallBack( Fl_Widget *w );

    static void staticScreenCB( Fl_Widget *w, void* data )
    {
        ( ( StructAssemblyScreen* )data )->CallBack( w );
    }

    virtual void AddOutputText( const string &text );

    virtual bool Update();
    virtual void UpdateAssemblyTab();
    virtual void UpdateStructTab();
    virtual void UpdateConnectionTab();
    virtual void UpdateDrawPartBrowser();

    virtual void LoadDrawObjs( vector< DrawObj* > &draw_obj_vec, bool always = false );
    virtual void MarkDOChanged();
    virtual bool GetVisBndBox( BndBox &bbox );

    ProcessUtil* getFeaMeshProcess()
    {
        return &m_FeaMeshProcess;
    }

private:

    GroupLayout m_ConsoleLayout;
    GroupLayout m_BorderConsoleLayout;
    GroupLayout m_AssemblyTabLayout;
    GroupLayout m_StructureTabLayout;
    GroupLayout m_ConnectionsTabLayout;
    GroupLayout m_FemTabLayout;

    //===== Console Items =====//
    Fl_Terminal* m_ConsoleDisplay;

    ProcessUtil m_FeaMeshProcess;

    //===== Common buttons =====//
    TriggerButton m_FeaReMeshAllButton;
    TriggerButton m_FeaMeshUnmeshedButton;
    TriggerButton m_FeaExportMeshButton;


    //===== Assembly Tab Items =====//
    TriggerButton m_AddAssemblyButton;
    TriggerButton m_DelAssemblyButton;

    ColResizeBrowser* m_AssemblySelectBrowser;
    vector < int > m_AssemblySelVec;
    vector < string > m_AssemblyIDs;

    StringInput m_AssemblyNameInput;

    //===== Structure Tab Items =====//
    ColResizeBrowser* m_StructureSelectBrowser;
    int m_StructureBrowserIndex;
    vector < int > m_StructureSelVec;

    Choice m_FeaStructureChoice;
    int m_StructureChoiceIndex;
    vector < string > m_StructIDs;

    TriggerButton m_AddFeaStructureButton;
    TriggerButton m_DelFeaStructureButton;
    TriggerButton m_AddAllFeaStructureButton;

    //===== Connection Items =====//
    ColResizeBrowser* m_ConnectionSelectBrowser;
    int m_ConnectionBrowserIndex;

    Choice m_ConnectionStartChoice;
    Choice m_ConnectionEndChoice;
    int m_ConnectionStartIndex;
    int m_ConnectionEndIndex;
    Choice m_ConnectionStartSurfIndxChoice;
    Choice m_ConnectionEndSurfIndxChoice;
    int m_ConnectionStartSurfIndex;
    int m_ConnectionEndSurfIndex;

    vector < string > m_FixPtIDs;
    vector < string > m_FixPtStructIDs;

    TriggerButton m_AddConnectionButton;
    TriggerButton m_DelConnectionButton;

    Choice m_FeaConnModeChoice;

    CheckButtonBit m_TxButton;
    CheckButtonBit m_TyButton;
    CheckButtonBit m_TzButton;
    CheckButtonBit m_RxButton;
    CheckButtonBit m_RyButton;
    CheckButtonBit m_RzButton;

    //===== FEM Items =====//
    ToggleButton m_StlFile;
    ToggleButton m_GmshFile;
    ToggleButton m_MassFile;
    ToggleButton m_NastFile;
    ToggleButton m_NkeyFile;
    ToggleButton m_CalcFile;

    TriggerButton m_SelectStlFile;
    TriggerButton m_SelectGmshFile;
    TriggerButton m_SelectMassFile;
    TriggerButton m_SelectNastFile;
    TriggerButton m_SelectNkeyFile;
    TriggerButton m_SelectCalcFile;

    StringOutput m_StlOutput;
    StringOutput m_GmshOutput;
    StringOutput m_MassOutput;
    StringOutput m_NastOutput;
    StringOutput m_NkeyOutput;
    StringOutput m_CalcOutput;

    ToggleButton m_DrawAsMeshButton;

    ToggleButton m_DrawMeshButton;
    ToggleButton m_ColorElementsButton;

    ToggleButton m_ColorByTag;
    ToggleButton m_ColorByReason;
    ToggleRadioGroup m_ColorByToggleGroup;

    ToggleButton m_DrawNodesToggle;
    ToggleButton m_DrawBCNodesToggle;
    ToggleButton m_DrawElementOrientVecToggle;

    Fl_Check_Browser* m_DrawPartSelectBrowser;

    TriggerButton m_DrawAllButton;
    TriggerButton m_HideAllButton;

    //==== Private Variables ====//

    vector < string > m_BatchIDs;

    vector < string > m_DrawBrowserMeshIDVec;
    vector < int > m_DrawBrowserIndexVec;

};

#endif
