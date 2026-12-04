//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// MeshTagBuilder.h:
//
// Fills a MeshTagTable from the model.  This is the one place tags read Geoms and SubSurfaces;
// a table, once built, stands on its own.
//
//////////////////////////////////////////////////////////////////////

#ifndef MESHTAGBUILDER_INCLUDED_
#define MESHTAGBUILDER_INCLUDED_

#include "MeshTagTable.h"

#include <string>
#include <vector>

class TMesh;

// Rebuild table with a part for each mesh of tmv and every subsurface of the model after them,
// then tag every triangle with its part and the subsurfaces it lies in.  With tag_subs false no
// subsurface tags; a non-empty sub_vec lists the only subsurfaces that do.
void SubTagTris( bool tag_subs, std::vector< TMesh* > &tmv, MeshTagTable &table,
                 const std::vector < std::string > & sub_vec = std::vector < std::string > () );

// The Geom data of the table's parts -- main surface count and control surfaces -- and the
// model's hinges.
void LoadTagGeomData( MeshTagTable &table );

// The table's IDs read as references: each to the copy of what it names, when that was read in
// with it, else unchanged.
void RemapTagTableIDs( MeshTagTable &table );

#endif
