---
title:  'OpenVSP'
---

OpenVSP is a parametric geometry tool for conceptual design.  The program is intended
to be easy to use with intuitive graphical interfaces that do not need much documentation.
Historically, OpenVSP had no in-program documentation.

There are certain areas where things get more complex and deep-dive documentation is
warranted.  These in-program help files will be added as needed, but this also presents an
opportunity for users to contribute.

## Using OpenVSP

- [Mouse and Keyboard](MouseKeyboard.md)

## Tools

- [Advanced Parameter Linking](AdvLink.md)
- [Attribute Explorer](AttributeExplorer.md)
- [CFD Mesh](CFDMesh.md)
- [OpenVSP for POGS](POGS.md)
- [Geometry Analysis](GeometryAnalysis.md)
- [Parasite Drag](ParasiteDrag.md)
- [Results Viewer](ResultsViewer.md)
- [Set Editor](SetEdit.md)
- [VSPAERO Results](VSPAEROResults.md)
- [Wave Drag](WaveDrag.md)

## Components

OpenVSP geometry is described via a set of parametric components.  Each serves a
particular purpose and can be added to a model as needed.


### Assemblies and Mechanisms

- [Blank](Blank.md)
- [Hinge](Hinge.md)


### Geometry

- [Wing](Wing.md)
- [Fuselage and Stack](FuselageStack.md)
   - [Engine Model](EngineModel.md)
   - [Stack Presets](StackPresets.md)
   - [Chevrons](Chevron.md)
- [Propeller](Propeller.md)
- [Ellipsoid](Ellipsoid.md)
- [Cobra](Cobra.md)
- [Pod](Pod.md)
- [Body of Revolution](BOR.md)
- [Gear](Gear.md)
- [Human](Human.md)

### Scripted Components

- [Custom Components](Custom.md)

### DATCOM Components

These components lay out geometry the way the DATCOM input does.  Their controls carry the names of its
namelists' inputs.

- [MDC_BOD](MdcBod.md)
- [MDC_PROTUB](MdcProtub.md)
- [MDC_INLET](MdcInlet.md)
- [MDC_FIN](MdcFin.md)

### Special Geometry

- [Conformal](Conformal.md)
- [Routing](Routing.md)
- [Clone](Clone.md)
- [Auxiliary](Auxiliary.md)

### Meshes and Imported Geometry

- [Mesh](Mesh.md)
- [NGon Mesh](NGonMesh.md)
- [Point Cloud](PtCloud.md)
- [Wireframe](Wire.md)

### Shared Capabilities

- Common Component Tabs
   - [Gen Tab](GenTab.md)
   - [XForm Tab](XFormTab.md)
   - [Mass Tab](MassTab.md)
   - [Sub Tab](SubTab.md)
- [Cross Section Curves](XSecCurves.md)
- [Airfoils](Airfoils.md)
- [Cross Sections and Skinning](XSecSkinning.md)
