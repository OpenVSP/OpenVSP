//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// CADutil.cpp
//
//////////////////////////////////////////////////////////////////////

#include "CADutil.h"
#include "VspSurf.h"
#include "PntNodeMerge.h"
#include "FileUtil.h"
#include "main.h"
#include <float.h>
#include <ctime>
#include <cfloat>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <iterator>
#include <sstream>

//===================================================================//
//=================        STEP Functions         ===================//
//===================================================================//

STEPutil::STEPutil( const int & len, const double & tol )
{
    context = nullptr;
    param_context = nullptr;
    shape_rep = nullptr;
    pshape = nullptr;
    file_name = nullptr;
    product = nullptr;

    // The registry contains information about types present in the current schema; SchemaInit is a function in the schema-specific SDAI library
    registry = new Registry( SchemaInit );

    // The InstMgr holds instances that have been created or that have been loaded from a file
    instance_list = new InstMgr();

    // STEPfile takes care of reading and writing Part 21 files
    sfile = new STEPfile( *registry, *instance_list, "", false );

    // Build file header
    header_instances = sfile->HeaderInstances();

    // A STEP real, which needs its decimal point
    char tolstr[64];
    snprintf( tolstr, sizeof( tolstr ), "%.17E", tol );

    STEPBoilerplate( (vsp::LEN_UNITS) len, tolstr );
}

STEPutil::~STEPutil()
{
    header_instances->DeleteInstances();
    instance_list->DeleteInstances();
    delete registry;
    delete instance_list;
    delete sfile;
}


STEPcomplex * STEPutil::Geometric_Context( const vsp::LEN_UNITS & len, const vsp::ANG_UNITS & angle, const char * tolstr )
{
    int instance_cnt = 0;
    STEPattribute * attr;
    STEPcomplex * stepcomplex;

    SdaiDimensional_exponents * dimensional_exp = new SdaiDimensional_exponents();
    dimensional_exp->length_exponent_( 0.0 );
    dimensional_exp->mass_exponent_( 0.0 );
    dimensional_exp->time_exponent_( 0.0 );
    dimensional_exp->electric_current_exponent_( 0.0 );
    dimensional_exp->thermodynamic_temperature_exponent_( 0.0 );
    dimensional_exp->amount_of_substance_exponent_( 0.0 );
    dimensional_exp->luminous_intensity_exponent_( 0.0 );
    instance_list->Append( ( SDAI_Application_instance * ) dimensional_exp, completeSE );
    instance_cnt++;

    STEPcomplex * ua_length;
    // First set up metric units if appropriate.  Default to mm.
    // If imperial units, set up mm to be used as base to define imperial units.
    Si_prefix pfx = Si_prefix__milli;
// Disable "enumeration values not handled in switch" warning
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wswitch"
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wswitch"
#endif
    switch( len )
    {
    case vsp::LEN_CM:
        pfx = Si_prefix__centi;
        break;
    case vsp::LEN_M:
        pfx = Si_prefix_unset;
        break;
    case vsp::LEN_MM:
    case vsp::LEN_IN:
    case vsp::LEN_FT:
    case vsp::LEN_YD:
    case vsp::LEN_UNITLESS:
        break;
    }
#if defined(__clang__)
#pragma clang diagnostic pop
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

    const char * ua_length_types[4] = { "length_unit", "named_unit", "si_unit", "*" };
    ua_length = new STEPcomplex( registry, ( const char ** ) ua_length_types, instance_cnt );
    stepcomplex = ua_length->head;
    while( stepcomplex )
    {
        if( !strcmp( stepcomplex->EntityName(), "Si_Unit" ) )
        {
            stepcomplex->ResetAttributes();
            while( ( attr = stepcomplex->NextAttribute() ) != nullptr )
            {
                if( !strcmp( attr->Name(), "prefix" ) )
                {
                    attr->Enum( new SdaiSi_prefix_var( pfx ) );
                }
                if( !strcmp( attr->Name(), "name" ) )
                {
                    attr->Enum( new SdaiSi_unit_name_var( Si_unit_name__metre ) );
                }
            }
        }
        stepcomplex = stepcomplex->sc;
    }
    instance_list->Append( ( SDAI_Application_instance * ) ua_length, completeSE );
    instance_cnt++;

    // If imperial, create conversion based unit.
    if( len >= vsp::LEN_IN )
    {
        STEPcomplex * len_mm = ua_length;

        char lenname[10] = {};
        lenname[0] = '\0';
        double lenconv = 1.0;

// Disable "enumeration values not handled in switch" warning
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wswitch"
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wswitch"
#endif
        switch( len )
        {
        case vsp::LEN_IN:
            strcat( lenname, "'INCH'\0" );
            lenconv = 25.4;
            break;
        case vsp::LEN_FT:
            strcat( lenname, "'FOOT'\0" );
            lenconv = 25.4 * 12.0;
            break;
        case vsp::LEN_YD:
            strcat( lenname, "'YARD'\0" );
            lenconv = 25.4 * 36.0;
            break;
        case vsp::LEN_MM:
        case vsp::LEN_CM:
        case vsp::LEN_M:
        case vsp::LEN_UNITLESS:
            break;
        }
#if defined(__clang__)
#pragma clang diagnostic pop
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

        SdaiUnit * len_unit = new SdaiUnit( ( SdaiNamed_unit * ) len_mm );

        SdaiMeasure_value * len_measure_value = new SdaiMeasure_value( lenconv, config_control_design::t_measure_value );
        len_measure_value->SetUnderlyingType( config_control_design::t_length_measure );

        SdaiLength_measure_with_unit * len_measure_with_unit = new SdaiLength_measure_with_unit();
        len_measure_with_unit->value_component_( len_measure_value );
        len_measure_with_unit->unit_component_( len_unit );
        instance_list->Append( ( SDAI_Application_instance * ) len_measure_with_unit, completeSE );
        instance_cnt++;

        SdaiDimensional_exponents * dimensional_exp_len = new SdaiDimensional_exponents();
        dimensional_exp_len->length_exponent_( 1.0 );
        dimensional_exp_len->mass_exponent_( 0.0 );
        dimensional_exp_len->time_exponent_( 0.0 );
        dimensional_exp_len->electric_current_exponent_( 0.0 );
        dimensional_exp_len->thermodynamic_temperature_exponent_( 0.0 );
        dimensional_exp_len->amount_of_substance_exponent_( 0.0 );
        dimensional_exp_len->luminous_intensity_exponent_( 0.0 );
        instance_list->Append( ( SDAI_Application_instance * ) dimensional_exp_len, completeSE );
        instance_cnt++;

        const char * ua_conv_len_types[4] = { "conversion_based_unit", "named_unit", "length_unit", "*" };
        ua_length = new STEPcomplex( registry, ( const char ** ) ua_conv_len_types, instance_cnt );
        stepcomplex = ua_length->head;
        while( stepcomplex )
        {
            if( !strcmp( stepcomplex->EntityName(), "Conversion_Based_Unit" ) )
            {
                stepcomplex->ResetAttributes();
                while( ( attr = stepcomplex->NextAttribute() ) != nullptr )
                {
                    if( !strcmp( attr->Name(), "name" ) )
                    {
                        attr->StrToVal( lenname );
                    }
                    if( !strcmp( attr->Name(), "conversion_factor" ) )
                    {
                        attr->Entity( ( STEPentity * )( len_measure_with_unit ) );
                    }
                }
            }
            if( !strcmp( stepcomplex->EntityName(), "Named_Unit" ) )
            {
                stepcomplex->ResetAttributes();
                while( ( attr = stepcomplex->NextAttribute() ) != nullptr )
                {
                    if( !strcmp( attr->Name(), "dimensions" ) )
                    {
                        attr->Entity( ( STEPentity * )( dimensional_exp_len ) );
                    }
                }
            }
            stepcomplex = stepcomplex->sc;
        }

        instance_list->Append( ( SDAI_Application_instance * ) ua_length, completeSE );
        instance_cnt++;
    }

    SdaiUncertainty_measure_with_unit * uncertainty = ( SdaiUncertainty_measure_with_unit * )registry->ObjCreate( "UNCERTAINTY_MEASURE_WITH_UNIT" );
    uncertainty->name_( "'DISTANCE_ACCURACY_VALUE'" );
    uncertainty->description_( "'Threshold below which geometry imperfections (such as overlaps) are not considered errors.'" );
    SdaiUnit * tol_unit = new SdaiUnit( ( SdaiNamed_unit * ) ua_length );
    uncertainty->ResetAttributes();
    {
        while( ( attr = uncertainty->NextAttribute() ) != nullptr )
        {
            if( !strcmp( attr->Name(), "unit_component" ) )
            {
                attr->Select( tol_unit );
            }
            if( !strcmp( attr->Name(), "value_component" ) )
            {
                attr->StrToVal( tolstr );
            }
            if( !strcmp( attr->Name(), "name" ) )
            {
                attr->StrToVal( "'closure'" );
            }
        }
    }
    instance_list->Append( ( SDAI_Application_instance * ) uncertainty, completeSE );
    instance_cnt++;

    // First set up radians as base angle unit.
    const char * ua_plane_angle_types[4] = { "named_unit", "plane_angle_unit", "si_unit", "*" };
    STEPcomplex * ua_plane_angle = new STEPcomplex( registry, ( const char ** ) ua_plane_angle_types, instance_cnt );
    stepcomplex = ua_plane_angle->head;
    while( stepcomplex )
    {
        if( !strcmp( stepcomplex->EntityName(), "Si_Unit" ) )
        {
            stepcomplex->ResetAttributes();
            while( ( attr = stepcomplex->NextAttribute() ) != nullptr )
            {
                if( !strcmp( attr->Name(), "name" ) )
                {
                    attr->Enum( new SdaiSi_unit_name_var( Si_unit_name__radian ) );
                }
            }
        }
        stepcomplex = stepcomplex->sc;
    }
    instance_list->Append( ( SDAI_Application_instance * ) ua_plane_angle, completeSE );
    instance_cnt++;

    // If degrees, create conversion based unit.
    if( angle == vsp::ANG_DEG )
    {
        STEPcomplex * ang_rad = ua_plane_angle;

        const double angconv = ( 3.14159265358979323846264338327950 / 180.0 );

        SdaiUnit * p_ang_unit = new SdaiUnit( ( SdaiNamed_unit * ) ang_rad );

        SdaiMeasure_value * p_ang_measure_value = new SdaiMeasure_value( angconv, config_control_design::t_measure_value );
        p_ang_measure_value->SetUnderlyingType( config_control_design::t_plane_angle_measure );

        SdaiPlane_angle_measure_with_unit * p_ang_measure_with_unit = new SdaiPlane_angle_measure_with_unit();
        p_ang_measure_with_unit->value_component_( p_ang_measure_value );
        p_ang_measure_with_unit->unit_component_( p_ang_unit );
        instance_list->Append( ( SDAI_Application_instance * ) p_ang_measure_with_unit, completeSE );
        instance_cnt++;

        const char * ua_conv_angle_types[4] = { "conversion_based_unit", "named_unit", "plane_angle_unit", "*" };
        ua_plane_angle = new STEPcomplex( registry, ( const char ** ) ua_conv_angle_types, instance_cnt );
        stepcomplex = ua_plane_angle->head;
        while( stepcomplex )
        {
            if( !strcmp( stepcomplex->EntityName(), "Conversion_Based_Unit" ) )
            {
                stepcomplex->ResetAttributes();
                while( ( attr = stepcomplex->NextAttribute() ) != nullptr )
                {
                    if( !strcmp( attr->Name(), "name" ) )
                    {
                        attr->StrToVal( "'DEGREES'" );
                    }
                    if( !strcmp( attr->Name(), "conversion_factor" ) )
                    {
                        attr->Entity( ( STEPentity * )( p_ang_measure_with_unit ) );
                    }
                }
            }
            if( !strcmp( stepcomplex->EntityName(), "Named_Unit" ) )
            {
                stepcomplex->ResetAttributes();
                while( ( attr = stepcomplex->NextAttribute() ) != nullptr )
                {
                    if( !strcmp( attr->Name(), "dimensions" ) )
                    {
                        attr->Entity( ( STEPentity * )( dimensional_exp ) );
                    }
                }
            }
            stepcomplex = stepcomplex->sc;
        }
        instance_list->Append( ( SDAI_Application_instance * ) ua_plane_angle, completeSE );
        instance_cnt++;
    }

    const char * ua_solid_angle_types[4] = { "named_unit", "si_unit", "solid_angle_unit", "*" };
    STEPcomplex * ua_solid_angle = new STEPcomplex( registry, ( const char ** ) ua_solid_angle_types, instance_cnt );
    stepcomplex = ua_solid_angle->head;
    while( stepcomplex )
    {
        if( !strcmp( stepcomplex->EntityName(), "Si_Unit" ) )
        {
            stepcomplex->ResetAttributes();
            while( ( attr = stepcomplex->NextAttribute() ) != nullptr )
            {
                if( !strcmp( attr->Name(), "name" ) )
                {
                    attr->Enum( new SdaiSi_unit_name_var( Si_unit_name__steradian ) );
                }
            }
        }
        stepcomplex = stepcomplex->sc;
    }
    instance_list->Append( ( SDAI_Application_instance * ) ua_solid_angle, completeSE );
    instance_cnt++;

    // All units set up, stored in: ua_length, ua_plane_angle, ua_solid_angle
    const char * entNmArr[5] = { "geometric_representation_context", "global_uncertainty_assigned_context", "global_unit_assigned_context", "representation_context", "*" };
    STEPcomplex * complex_entity = new STEPcomplex( registry, ( const char ** ) entNmArr, instance_cnt );
    stepcomplex = complex_entity->head;

    while( stepcomplex )
    {

        if( !strcmp( stepcomplex->EntityName(), "Geometric_Representation_Context" ) )
        {
            stepcomplex->ResetAttributes();
            while( ( attr = stepcomplex->NextAttribute() ) != nullptr )
            {
                if( !strcmp( attr->Name(), "coordinate_space_dimension" ) )
                {
                    attr->StrToVal( "3" );
                }
            }
        }

        if( !strcmp( stepcomplex->EntityName(), "Global_Uncertainty_Assigned_Context" ) )
        {
            stepcomplex->ResetAttributes();
            while( ( attr = stepcomplex->NextAttribute() ) != nullptr )
            {
                if( !strcmp( attr->Name(), "uncertainty" ) )
                {
                    EntityAggregate * unc_agg = new EntityAggregate();
                    unc_agg->AddNode( new EntityNode( ( SDAI_Application_instance * ) uncertainty ) );
                    attr->Aggregate( unc_agg );
                }
            }

        }

        if( !strcmp( stepcomplex->EntityName(), "Global_Unit_Assigned_Context" ) )
        {
            stepcomplex->ResetAttributes();
            while( ( attr = stepcomplex->NextAttribute() ) != nullptr )
            {
                if( !strcmp( attr->Name(), "units" ) )
                {
                    EntityAggregate * unit_assigned_agg = new EntityAggregate();
                    unit_assigned_agg->AddNode( new EntityNode( ( SDAI_Application_instance * ) ua_length ) );
                    unit_assigned_agg->AddNode( new EntityNode( ( SDAI_Application_instance * ) ua_plane_angle ) );
                    unit_assigned_agg->AddNode( new EntityNode( ( SDAI_Application_instance * ) ua_solid_angle ) );
                    attr->Aggregate( unit_assigned_agg );
                }
            }
        }

        if( !strcmp( stepcomplex->EntityName(), "Representation_Context" ) )
        {
            stepcomplex->ResetAttributes();
            while( ( attr = stepcomplex->NextAttribute() ) != nullptr )
            {
                if( !strcmp( attr->Name(), "context_identifier" ) )
                {
                    attr->StrToVal( "'STANDARD'" );
                }
                if( !strcmp( attr->Name(), "context_type" ) )
                {
                    attr->StrToVal( "'3D'" );
                }
            }
        }
        stepcomplex = stepcomplex->sc;
    }
    instance_list->Append( ( SDAI_Application_instance * ) complex_entity, completeSE );
    instance_cnt++;

    return complex_entity;
}

SdaiCartesian_point * STEPutil::MakePoint2D( const double & u, const double & v )
{
    SdaiCartesian_point * pnt = ( SdaiCartesian_point * ) registry->ObjCreate( "CARTESIAN_POINT" );
    pnt->name_( "''" );

    RealAggregate * coords = pnt->coordinates_();

    RealNode * unode = new RealNode();
    unode->value = u;
    coords->AddNode( unode );

    RealNode * vnode = new RealNode();
    vnode->value = v;
    coords->AddNode( vnode );

    instance_list->Append( ( SDAI_Application_instance * ) pnt, completeSE );

    return pnt;
}

STEPcomplex * STEPutil::Parametric_Context()
{
    if ( param_context )
    {
        return param_context;
    }

    const char * entNmArr[4] = { "geometric_representation_context", "parametric_representation_context", "representation_context", "*" };
    param_context = new STEPcomplex( registry, ( const char ** ) entNmArr, 0 );

    STEPattribute * attr;
    STEPcomplex * stepcomplex = param_context->head;

    while( stepcomplex )
    {
        if( !strcmp( stepcomplex->EntityName(), "Geometric_Representation_Context" ) )
        {
            stepcomplex->ResetAttributes();
            while( ( attr = stepcomplex->NextAttribute() ) != nullptr )
            {
                if( !strcmp( attr->Name(), "coordinate_space_dimension" ) )
                {
                    attr->StrToVal( "2" );
                }
            }
        }

        if( !strcmp( stepcomplex->EntityName(), "Representation_Context" ) )
        {
            stepcomplex->ResetAttributes();
            while( ( attr = stepcomplex->NextAttribute() ) != nullptr )
            {
                if( !strcmp( attr->Name(), "context_identifier" ) )
                {
                    attr->StrToVal( "'2D SPACE'" );
                }
                if( !strcmp( attr->Name(), "context_type" ) )
                {
                    attr->StrToVal( "''" );
                }
            }
        }
        stepcomplex = stepcomplex->sc;
    }
    instance_list->Append( ( SDAI_Application_instance * ) param_context, completeSE );

    return param_context;
}

SdaiCartesian_point * STEPutil::MakePoint( const double & x, const double & y, const double & z )
{
    SdaiCartesian_point * pnt = ( SdaiCartesian_point * ) registry->ObjCreate( "CARTESIAN_POINT" );
    pnt->name_( "''" );

    RealAggregate * coords = pnt->coordinates_();

    RealNode * xnode = new RealNode();
    xnode->value = x;
    coords->AddNode( xnode );

    RealNode * ynode = new RealNode();
    ynode->value = y;
    coords->AddNode( ynode );

    RealNode * znode = new RealNode();
    znode->value = z;
    coords->AddNode( znode );

    instance_list->Append( ( SDAI_Application_instance * ) pnt, completeSE );

    return pnt;
}

SdaiDirection * STEPutil::MakeDirection( const double & x, const double & y, const double & z )
{
    SdaiDirection * dir = ( SdaiDirection * ) registry->ObjCreate( "DIRECTION" );
    dir->name_( "''" );

    RealAggregate * components = dir->direction_ratios_();

    RealNode * xnode = new RealNode();
    xnode->value = x;
    components->AddNode( xnode );

    RealNode * ynode = new RealNode();
    ynode->value = y;
    components->AddNode( ynode );

    RealNode * znode = new RealNode();
    znode->value = z;
    components->AddNode( znode );

    instance_list->Append( ( SDAI_Application_instance * ) dir, completeSE );

    return dir;
}

SdaiAxis2_placement_3d * STEPutil::DefaultAxis( )
{
    SdaiCartesian_point * pnt = MakePoint( 0.0, 0.0, 0.0 );
    SdaiDirection * axis = MakeDirection( 0.0, 0.0, 1.0 );
    SdaiDirection * refd = MakeDirection( 1.0, 0.0, 0.0 );

    SdaiAxis2_placement_3d * placement = ( SdaiAxis2_placement_3d * ) registry->ObjCreate( "AXIS2_PLACEMENT_3D" );
    placement->name_( "''" );
    placement->location_( pnt );
    placement->axis_( axis );
    placement->ref_direction_( refd );

    instance_list->Append( ( SDAI_Application_instance * ) placement, completeSE );

    return placement;
}

SdaiDate_and_time * STEPutil::DateTime( )
{
    // The local time, and its offset from UTC
    std::time_t now = std::time( nullptr );
    std::tm loc = std::tm();
    std::tm utc = std::tm();
#ifdef _WIN32
    localtime_s( &loc, &now );
    gmtime_s( &utc, &now );
#else
    localtime_r( &now, &loc );
    gmtime_r( &now, &utc );
#endif

    // mktime reads the UTC time as local, so it trails now by the offset
    utc.tm_isdst = loc.tm_isdst;
    int offset = ( int ) std::difftime( now, std::mktime( &utc ) );

    SdaiCalendar_date * caldate = ( SdaiCalendar_date * ) registry->ObjCreate( "CALENDAR_DATE" );
    instance_list->Append( ( SDAI_Application_instance * ) caldate, completeSE );
    caldate->year_component_( loc.tm_year + 1900 );
    caldate->month_component_( loc.tm_mon + 1 );
    caldate->day_component_( loc.tm_mday );

    SdaiCoordinated_universal_time_offset * tzone = ( SdaiCoordinated_universal_time_offset * ) registry->ObjCreate( "COORDINATED_UNIVERSAL_TIME_OFFSET" );
    instance_list->Append( ( SDAI_Application_instance * ) tzone, completeSE );
    if ( offset < 0 )
    {
        tzone->sense_( Ahead_or_behind__behind );
        offset = -offset;
    }
    else
    {
        tzone->sense_( Ahead_or_behind__ahead );
    }
    tzone->hour_offset_( offset / 3600 );
    tzone->minute_offset_( ( offset % 3600 ) / 60 );

    SdaiLocal_time * loctime = ( SdaiLocal_time * ) registry->ObjCreate( "LOCAL_TIME" );
    instance_list->Append( ( SDAI_Application_instance * ) loctime, completeSE );
    loctime->hour_component_( loc.tm_hour );
    loctime->minute_component_( loc.tm_min );
    loctime->second_component_( loc.tm_sec );
    loctime->zone_( tzone );

    SdaiDate_and_time * date_time = ( SdaiDate_and_time * ) registry->ObjCreate( "DATE_AND_TIME" );
    instance_list->Append( ( SDAI_Application_instance * )date_time, completeSE );
    date_time->date_component_( caldate );
    date_time->time_component_( loctime );

    return date_time;
}

SdaiSecurity_classification * STEPutil::Classification( SdaiPerson_and_organization * per_org, SdaiDate_and_time * date_time, SdaiProduct_definition_formation_with_specified_source * prod_def_form )
{
    SdaiSecurity_classification_level * level = ( SdaiSecurity_classification_level * ) registry->ObjCreate( "SECURITY_CLASSIFICATION_LEVEL" );
    instance_list->Append( ( SDAI_Application_instance * ) level, completeSE );
    level->name_( "'unclassified'" );

    SdaiSecurity_classification * clas = ( SdaiSecurity_classification * ) registry->ObjCreate( "SECURITY_CLASSIFICATION" );
    instance_list->Append( ( SDAI_Application_instance * ) clas, completeSE );
    clas->name_( "''" );
    clas->purpose_( "''" );
    clas->security_level_( level );

    SdaiCc_design_security_classification * des_class = ( SdaiCc_design_security_classification * ) registry->ObjCreate( "CC_DESIGN_SECURITY_CLASSIFICATION" );
    instance_list->Append( ( SDAI_Application_instance * ) des_class, completeSE );
    des_class->assigned_security_classification_( clas );
    des_class->items_()->AddNode( new EntityNode( ( SDAI_Application_instance * ) prod_def_form ) );

    SdaiPerson_and_organization_role * class_role = ( SdaiPerson_and_organization_role * ) registry->ObjCreate( "PERSON_AND_ORGANIZATION_ROLE" );
    instance_list->Append( ( SDAI_Application_instance * ) class_role, completeSE );
    class_role->name_( "'classification_officer'" );

    SdaiCc_design_person_and_organization_assignment * class_personorg = ( SdaiCc_design_person_and_organization_assignment * ) registry->ObjCreate( "CC_DESIGN_PERSON_AND_ORGANIZATION_ASSIGNMENT" );
    instance_list->Append( ( SDAI_Application_instance * ) class_personorg, completeSE );
    class_personorg->assigned_person_and_organization_( per_org );
    class_personorg->items_()->AddNode( new EntityNode( ( SDAI_Application_instance * ) clas ) );
    class_personorg->role_( class_role );

    SdaiDate_time_role * class_datetime = ( SdaiDate_time_role * ) registry->ObjCreate( "DATE_TIME_ROLE" );
    instance_list->Append( ( SDAI_Application_instance * ) class_datetime, completeSE );
    class_datetime->name_( "'classification_date'" );

    SdaiCc_design_date_and_time_assignment * assign = ( SdaiCc_design_date_and_time_assignment * ) registry->ObjCreate( "CC_DESIGN_DATE_AND_TIME_ASSIGNMENT" );
    instance_list->Append( ( SDAI_Application_instance * ) assign, completeSE );
    assign->assigned_date_and_time_( date_time );
    assign->items_()->AddNode( new EntityNode( ( SDAI_Application_instance * ) clas ) );
    assign->role_( class_datetime );

    return clas;
}


void  STEPutil::STEPBoilerplate( const vsp::LEN_UNITS & len, const char * tolstr  )
{

    // Increment FileId so entities start at #1 instead of #0.
    instance_list->NextFileId();

    registry->ResetSchemas();
    registry->ResetEntities();

    // STEPfile stamps the time as it writes
    SdaiFile_name * fn = ( SdaiFile_name * ) sfile->HeaderDefaultFileName();
    header_instances->Append( ( SDAI_Application_instance * ) fn, completeSE );
    fn->name_( "''" );
    fn->time_stamp_( "''" );
    fn->author_()->AddNode( new StringNode( "''" ) );
    fn->organization_()->AddNode( new StringNode( "''" ) );
    fn->preprocessor_version_( "''" );
    fn->originating_system_( "'" + string( VSPVERSION4 ) + "'" );
    fn->authorization_( "''" );
    file_name = fn;

    SdaiFile_description * fd = ( SdaiFile_description * ) sfile->HeaderDefaultFileDescription();
    header_instances->Append( ( SDAI_Application_instance * ) fd, completeSE );
    fd->description_()->AddNode( new StringNode( "''" ) );
    fd->implementation_level_( "'2;1'" );

    SdaiFile_schema * fs = ( SdaiFile_schema * ) sfile->HeaderDefaultFileSchema();
    header_instances->Append( ( SDAI_Application_instance * ) fs, completeSE );
    fs->schema_identifiers_()->AddNode( new StringNode( "'CONFIG_CONTROL_DESIGN'" ) );


    // Build file data.  The entities have been created and added in order such that no entity
    // references a later entity.  This is not required, but has been done to give a logical
    // flow to the source and the resulting STEP file.

    // Date and time of writing.
    SdaiDate_and_time * date_time = DateTime( );

    // Global units and tolerance.
    context = Geometric_Context( len, vsp::ANG_DEG, tolstr );

    // Primary coordinate system.
    SdaiAxis2_placement_3d * orig_transform = DefaultAxis( );

    // Basic context through product and shape representation
    SdaiApplication_context * app_context = ( SdaiApplication_context * ) registry->ObjCreate( "APPLICATION_CONTEXT" );
    instance_list->Append( ( SDAI_Application_instance * ) app_context, completeSE );
    app_context->application_( "'configuration controlled 3d designs of mechanical parts and assemblies'" );

    SdaiMechanical_context * mech_context = ( SdaiMechanical_context * ) registry->ObjCreate( "MECHANICAL_CONTEXT" );
    instance_list->Append( ( SDAI_Application_instance * ) mech_context, completeSE );
    mech_context->name_( "''" );
    mech_context->discipline_type_( "'mechanical'" );
    mech_context->frame_of_reference_( app_context );

    SdaiApplication_protocol_definition * app_protocol = ( SdaiApplication_protocol_definition * ) registry->ObjCreate( "APPLICATION_PROTOCOL_DEFINITION" );
    instance_list->Append( ( SDAI_Application_instance * ) app_protocol, completeSE );
    app_protocol->status_( "'international standard'" );
    app_protocol->application_protocol_year_( 1994 );
    app_protocol->application_interpreted_model_schema_name_( "'config_control_design'" );
    app_protocol->application_( app_context );

    SdaiDesign_context * design_context = ( SdaiDesign_context * ) registry->ObjCreate( "DESIGN_CONTEXT" );
    instance_list->Append( ( SDAI_Application_instance * ) design_context, completeSE );
    design_context->name_( "''" );
    design_context->life_cycle_stage_( "'design'" );
    design_context->frame_of_reference_( app_context );

    SdaiProduct * prod = ( SdaiProduct * ) registry->ObjCreate( "PRODUCT" );
    instance_list->Append( ( SDAI_Application_instance * ) prod, completeSE );
    prod->id_( "''" );
    prod->name_( "''" );
    prod->description_( "''" );
    product = prod;
    prod->frame_of_reference_()->AddNode( new EntityNode( ( SDAI_Application_instance * ) mech_context ) );

    SdaiProduct_related_product_category * prodcat = ( SdaiProduct_related_product_category * ) registry->ObjCreate( "PRODUCT_RELATED_PRODUCT_CATEGORY" );
    instance_list->Append( ( SDAI_Application_instance * ) prodcat, completeSE );
    prodcat->name_( "'assembly'" );
    prodcat->description_( "''" );
    prodcat->products_()->AddNode( new EntityNode( ( SDAI_Application_instance * ) prod ) );

    SdaiProduct_definition_formation_with_specified_source * prod_def_form = ( SdaiProduct_definition_formation_with_specified_source * ) registry->ObjCreate( "PRODUCT_DEFINITION_FORMATION_WITH_SPECIFIED_SOURCE" );
    instance_list->Append( ( SDAI_Application_instance * ) prod_def_form, completeSE );
    prod_def_form->id_( "''" );
    prod_def_form->description_( "''" );
    prod_def_form->of_product_( prod );
    prod_def_form->make_or_buy_( Source__made );

    SdaiProduct_definition * prod_def = ( SdaiProduct_definition * ) registry->ObjCreate( "PRODUCT_DEFINITION" );
    instance_list->Append( ( SDAI_Application_instance * ) prod_def, completeSE );
    prod_def->id_( "''" );
    prod_def->description_( "''" );
    prod_def->frame_of_reference_( design_context );
    prod_def->formation_( prod_def_form );

    pshape = ( SdaiProduct_definition_shape * ) registry->ObjCreate( "PRODUCT_DEFINITION_SHAPE" );
    instance_list->Append( ( SDAI_Application_instance * ) pshape, completeSE );
    pshape->name_( "''" );
    pshape->description_( "'ProductShapeDescription'" );
    pshape->definition_( new SdaiCharacterized_definition( new SdaiCharacterized_product_definition( prod_def ) ) );

    shape_rep = ( SdaiShape_representation * ) registry->ObjCreate( "SHAPE_REPRESENTATION" );
    instance_list->Append( ( SDAI_Application_instance * ) shape_rep, completeSE );
    shape_rep->name_( "''" ); // Document?
    shape_rep->items_()->AddNode( new EntityNode( ( SDAI_Application_instance * ) orig_transform ) );
    shape_rep->context_of_items_( ( SdaiRepresentation_context * ) context );

    SdaiShape_definition_representation * shape_def_rep = ( SdaiShape_definition_representation * ) registry->ObjCreate( "SHAPE_DEFINITION_REPRESENTATION" );
    instance_list->Append( ( SDAI_Application_instance * ) shape_def_rep, completeSE );
    shape_def_rep->definition_( pshape );
    shape_def_rep->used_representation_( shape_rep );


    // Stand-in person and org.
    SdaiPerson * person = ( SdaiPerson * ) registry->ObjCreate( "PERSON" );
    instance_list->Append( ( SDAI_Application_instance * ) person, completeSE );
    person->id_( "''" );
    person->last_name_( "'Doe'" );
    person->first_name_( "'John'" );

    SdaiOrganization * org = ( SdaiOrganization * ) registry->ObjCreate( "ORGANIZATION" );
    instance_list->Append( ( SDAI_Application_instance * ) org, completeSE );
    org->id_( "''" );
    org->name_( "''" );
    org->description_( "''" );

    SdaiPerson_and_organization * per_org = ( SdaiPerson_and_organization * ) registry->ObjCreate( "PERSON_AND_ORGANIZATION" );
    instance_list->Append( ( SDAI_Application_instance * ) per_org, completeSE );
    per_org->the_person_( person );
    per_org->the_organization_( org );


    // Required roles.
    SdaiPerson_and_organization_role * creator_role = ( SdaiPerson_and_organization_role * ) registry->ObjCreate( "PERSON_AND_ORGANIZATION_ROLE" );
    instance_list->Append( ( SDAI_Application_instance * ) creator_role, completeSE );
    creator_role->name_( "'creator'" );

    SdaiPerson_and_organization_role * owner_role = ( SdaiPerson_and_organization_role * ) registry->ObjCreate( "PERSON_AND_ORGANIZATION_ROLE" );
    instance_list->Append( ( SDAI_Application_instance * ) owner_role, completeSE );
    owner_role->name_( "'design_owner'" );

    SdaiPerson_and_organization_role * supplier_role = ( SdaiPerson_and_organization_role * ) registry->ObjCreate( "PERSON_AND_ORGANIZATION_ROLE" );
    instance_list->Append( ( SDAI_Application_instance * ) supplier_role, completeSE );
    supplier_role->name_( "'design_supplier'" );


    // Basic approval.
    SdaiApproval_status * approval_status = ( SdaiApproval_status * ) registry->ObjCreate( "APPROVAL_STATUS" );
    instance_list->Append( ( SDAI_Application_instance * ) approval_status, completeSE );
    approval_status->name_( "'approved'" );

    SdaiApproval * approval = ( SdaiApproval * ) registry->ObjCreate( "APPROVAL" );
    instance_list->Append( ( SDAI_Application_instance * ) approval, completeSE );
    approval->status_( approval_status );
    approval->level_( "''" );

    SdaiApproval_date_time * app_date_time = ( SdaiApproval_date_time * ) registry->ObjCreate( "APPROVAL_DATE_TIME" );
    instance_list->Append( ( SDAI_Application_instance * ) app_date_time, completeSE );
    app_date_time->date_time_( new SdaiDate_time_select( date_time ) );
    app_date_time->dated_approval_( approval );

    SdaiApproval_role * app_role = ( SdaiApproval_role * ) registry->ObjCreate( "APPROVAL_ROLE" );
    instance_list->Append( ( SDAI_Application_instance * ) app_role, completeSE );
    app_role->role_( "'approver'" );

    SdaiApproval_person_organization * app_per_org = ( SdaiApproval_person_organization * ) registry->ObjCreate( "APPROVAL_PERSON_ORGANIZATION" );
    instance_list->Append( ( SDAI_Application_instance * ) app_per_org, completeSE );
    app_per_org->person_organization_( new SdaiPerson_organization_select( per_org ) );
    app_per_org->authorized_approval_( approval );
    app_per_org->role_( app_role );


    // Basic Classification.
    SdaiSecurity_classification * clas = Classification( per_org, date_time, prod_def_form );


    // Basic CC approval.
    SdaiCc_design_approval * desapproval = ( SdaiCc_design_approval * ) registry->ObjCreate( "CC_DESIGN_APPROVAL" );
    instance_list->Append( ( SDAI_Application_instance * ) desapproval, completeSE );
    desapproval->assigned_approval_( approval );
    desapproval->items_()->AddNode( new EntityNode( ( SDAI_Application_instance * ) prod_def ) );
    desapproval->items_()->AddNode( new EntityNode( ( SDAI_Application_instance * ) prod_def_form ) );
    desapproval->items_()->AddNode( new EntityNode( ( SDAI_Application_instance * ) clas ) );

    SdaiCc_design_person_and_organization_assignment * creatorpersonorg = ( SdaiCc_design_person_and_organization_assignment * ) registry->ObjCreate( "CC_DESIGN_PERSON_AND_ORGANIZATION_ASSIGNMENT" );
    instance_list->Append( ( SDAI_Application_instance * ) creatorpersonorg, completeSE );
    creatorpersonorg->assigned_person_and_organization_( per_org );
    creatorpersonorg->items_()->AddNode( new EntityNode( ( SDAI_Application_instance * ) prod_def ) );
    creatorpersonorg->items_()->AddNode( new EntityNode( ( SDAI_Application_instance * ) prod_def_form ) );
    creatorpersonorg->role_( creator_role );

    SdaiCc_design_person_and_organization_assignment * supplierpersonorg = ( SdaiCc_design_person_and_organization_assignment * ) registry->ObjCreate( "CC_DESIGN_PERSON_AND_ORGANIZATION_ASSIGNMENT" );
    instance_list->Append( ( SDAI_Application_instance * ) supplierpersonorg, completeSE );
    supplierpersonorg->assigned_person_and_organization_( per_org );
    supplierpersonorg->items_()->AddNode( new EntityNode( ( SDAI_Application_instance * ) prod_def_form ) );
    supplierpersonorg->role_( supplier_role );

    SdaiDate_time_role * datetimerole = ( SdaiDate_time_role * ) registry->ObjCreate( "DATE_TIME_ROLE" );
    instance_list->Append( ( SDAI_Application_instance * ) datetimerole, completeSE );
    datetimerole->name_( "'creation_date'" );

    SdaiCc_design_date_and_time_assignment * assign = ( SdaiCc_design_date_and_time_assignment * ) registry->ObjCreate( "CC_DESIGN_DATE_AND_TIME_ASSIGNMENT" );
    instance_list->Append( ( SDAI_Application_instance * ) assign, completeSE );
    assign->assigned_date_and_time_( date_time );
    assign->items_()->AddNode( new EntityNode( ( SDAI_Application_instance * ) prod_def ) );
    assign->role_( datetimerole );

    SdaiCc_design_person_and_organization_assignment * ownerpersonorg = ( SdaiCc_design_person_and_organization_assignment * ) registry->ObjCreate( "CC_DESIGN_PERSON_AND_ORGANIZATION_ASSIGNMENT" );
    instance_list->Append( ( SDAI_Application_instance * ) ownerpersonorg, completeSE );
    ownerpersonorg->assigned_person_and_organization_( per_org );
    ownerpersonorg->items_()->AddNode( new EntityNode( ( SDAI_Application_instance * ) prod ) );
    ownerpersonorg->role_( owner_role );
}

// Text as a STEP string, quotes included: a quote or backslash doubled, a control character
// written as its code in a \X\ escape, and anything past ASCII as its Unicode code point in a
// \X2\ or \X4\ escape
string STEPString( const string &text )
{
    string out = "'";

    size_t i = 0;
    while ( i < text.size() )
    {
        unsigned char c = ( unsigned char ) text[i];

        if ( c < 0x20 || c == 0x7F )
        {
            char esc[8];
            snprintf( esc, sizeof( esc ), "\\X\\%02X", ( unsigned int ) c );
            out += esc;
            i++;
            continue;
        }

        if ( c < 0x80 )
        {
            out.push_back( ( char ) c );
            if ( c == '\'' || c == '\\' )
            {
                out.push_back( ( char ) c );
            }
            i++;
            continue;
        }

        // UTF-8: the lead byte gives the length
        int nextra = 0;
        unsigned int code = 0;
        if ( ( c & 0xE0 ) == 0xC0 )
        {
            nextra = 1;
            code = c & 0x1F;
        }
        else if ( ( c & 0xF0 ) == 0xE0 )
        {
            nextra = 2;
            code = c & 0x0F;
        }
        else if ( ( c & 0xF8 ) == 0xF0 )
        {
            nextra = 3;
            code = c & 0x07;
        }
        else
        {
            code = c;
        }

        i++;
        for ( int k = 0; k < nextra && i < text.size(); k++ )
        {
            code = ( code << 6 ) | ( ( unsigned char ) text[i] & 0x3F );
            i++;
        }

        char buf[32];
        if ( code <= 0xFFFF )
        {
            snprintf( buf, sizeof( buf ), "\\X2\\%04X\\X0\\", code );
        }
        else
        {
            snprintf( buf, sizeof( buf ), "\\X4\\%08X\\X0\\", code );
        }
        out.append( buf );
    }

    out.push_back( '\'' );
    return out;
}

void STEPutil::WriteFile( const string &fname )
{
    string path, file;
    GetPathFile( fname, path, file );

    file_name->name_( STEPString( file ) );
    product->id_( STEPString( GetBasename( file ) ) );
    product->name_( STEPString( GetBasename( file ) ) );

    sfile->WriteExchangeFile( fname.c_str() );
    if( sfile->Error().severity() < SEVERITY_USERMSG )
    {
        sfile->Error().PrintContents( std::cout );
    }
}

SdaiSurface* STEPutil::MakeSurf( piecewise_surface_type& s, const string& label, bool mergepts, double merge_tol )
{
    // Surface control points and 2D indexes
    vector< vector< int > > ptindxs;
    vector< vec3d > allPntVec;

    piecewise_surface_type::index_type nupatch, nvpatch;
    piecewise_surface_type::index_type maxu, maxv;
    piecewise_surface_type::index_type nupts, nvpts;

    ExtractCPts( s, ptindxs, allPntVec, maxu, maxv, nupatch, nvpatch, nupts, nvpts );

    SdaiB_spline_surface_with_knots* surf = (SdaiB_spline_surface_with_knots*)registry->ObjCreate( "B_SPLINE_SURFACE_WITH_KNOTS" );
    instance_list->Append( (SDAI_Application_instance*)surf, completeSE );
    surf->u_degree_( maxu );
    surf->v_degree_( maxv );

    if ( label.size() > 0 )
    {
        surf->name_( STEPString( "Surf_" + label ) );
    }
    else
    {
        surf->name_( "''" );
    }

    // Indicate if the surface is closed in the U or V directions
    if ( s.closed_u() )
    {
        surf->u_closed_( SDAI_LOGICAL( LTrue ) );
    }
    else
    {
        surf->u_closed_( SDAI_LOGICAL( LFalse ) );
    }

    if ( s.closed_v() )
    {
        surf->v_closed_( SDAI_LOGICAL( LTrue ) );
    }
    else
    {
        surf->v_closed_( SDAI_LOGICAL( LFalse ) );
    }

    surf->self_intersect_( SDAI_LOGICAL( LFalse ) );
    surf->surface_form_( B_spline_surface_form__unspecified );

    PntNodeCloud pnCloud;
    vector < SdaiCartesian_point* > usedPts;

    if ( mergepts )
    {
        //==== Build Map ====//
        pnCloud.AddPntNodes( allPntVec );

        //==== Use NanoFlann to Find Close Points and Group ====//
        IndexPntNodes( pnCloud, merge_tol );

        //==== Load Used Points ====//
        for ( int i = 0; i < (int)allPntVec.size(); i++ )
        {
            if ( pnCloud.UsedNode( i ) )
            {
                const vec3d& p = allPntVec[i];
                SdaiCartesian_point* pt = MakePoint( p.x(), p.y(), p.z() );
                usedPts.push_back( pt );
            }
        }
    }
    else
    {
        for ( int i = 0; i < (int)allPntVec.size(); i++ )
        {
            const vec3d& p = allPntVec[i];
            SdaiCartesian_point* pt = MakePoint( p.x(), p.y(), p.z() );
            usedPts.push_back( pt );
        }
    }

    for ( int i = 0; i < nupts; ++i )
    {
        std::ostringstream ss;
        ss << "(";
        for ( int j = 0; j < nvpts; j++ )
        {
            int pindx = ptindxs[i][j];

            SdaiCartesian_point* pt;

            if ( mergepts )
            {
                pt = usedPts[pnCloud.GetNodeUsedIndex( pindx )];
            }
            else
            {
                pt = usedPts[pindx];
            }
            ss << "#" << pt->GetFileId();

            if ( j < nvpts - 1 )
            {
                ss << ", ";
            }
        }
        ss << ")";
        surf->control_points_list_()->AddNode( new GenericAggrNode( ss.str().c_str() ) );
    }

    piecewise_surface_type::index_type ip, jp;

    // The knots are the surface's own parameters, so a point has the same (u, v) in the file
    vector < double > upmap, vpmap;
    s.get_pmap_uv( upmap, vpmap );

    surf->u_multiplicities_()->AddNode( new IntNode( maxu + 1 ) );
    surf->u_knots_()->AddNode( new RealNode( upmap[0] ) );
    for ( ip = 1; ip < nupatch; ++ip )
    {
        surf->u_multiplicities_()->AddNode( new IntNode( maxu ) );
        surf->u_knots_()->AddNode( new RealNode( upmap[ip] ) );
    }
    surf->u_multiplicities_()->AddNode( new IntNode( maxu + 1 ) );
    surf->u_knots_()->AddNode( new RealNode( upmap[nupatch] ) );

    surf->v_multiplicities_()->AddNode( new IntNode( maxv + 1 ) );
    surf->v_knots_()->AddNode( new RealNode( vpmap[0] ) );
    for ( jp = 1; jp < nvpatch; ++jp )
    {
        surf->v_multiplicities_()->AddNode( new IntNode( maxv ) );
        surf->v_knots_()->AddNode( new RealNode( vpmap[jp] ) );
    }
    surf->v_multiplicities_()->AddNode( new IntNode( maxv + 1 ) );
    surf->v_knots_()->AddNode( new RealNode( vpmap[nvpatch] ) );

    surf->knot_spec_( Knot_type__piecewise_bezier_knots );

    return (SdaiSurface*)surf;
}

SdaiVertex_point* STEPutil::MakeVertex( const vec3d &vertex )
{
    SdaiCartesian_point* cart_pnt = MakePoint( vertex.x(), vertex.y(), vertex.z() );
    SdaiVertex_point* vert_pnt = (SdaiVertex_point*)registry->ObjCreate( "VERTEX_POINT" );
    instance_list->Append( (SDAI_Application_instance*)vert_pnt, completeSE );
    vert_pnt->name_( "''" );
    vert_pnt->vertex_geometry_( cart_pnt );
    return vert_pnt;
}

SdaiB_spline_curve_with_knots* STEPutil::MakeCurve( const vector < vec3d > &cp_vec, int deg, const vector < double > &break_vec, const string& label,
                                                    bool closed_curve, bool mergepnts, double merge_tol )
{
    int npts = (int)cp_vec.size();

    SdaiB_spline_curve_with_knots* curve = (SdaiB_spline_curve_with_knots*)registry->ObjCreate( "B_SPLINE_CURVE_WITH_KNOTS" );
    instance_list->Append( (SDAI_Application_instance*)curve, completeSE );
    curve->degree_( deg );
    curve->closed_curve_( SDAI_LOGICAL( closed_curve ) );

    if ( label.size() > 0 )
    {
        curve->name_( STEPString( "Curve_" + label ) );
    }
    else
    {
        curve->name_( "''" );
    }

    curve->self_intersect_( SDAI_LOGICAL( LFalse ) );

    if ( deg == 1 )
    {
        curve->curve_form_( B_spline_curve_form__polyline_form );
    }
    else
    {
        curve->curve_form_( B_spline_curve_form__unspecified );
    }

    // Coincident control points share one CARTESIAN_POINT when merging
    vector < SdaiCartesian_point* > pt_vec( npts );

    if ( mergepnts )
    {
        PntNodeCloud pnCloud;
        pnCloud.AddPntNodes( cp_vec );
        IndexPntNodes( pnCloud, merge_tol );

        vector < SdaiCartesian_point* > usedPts;
        for ( int j = 0; j < npts; j++ )
        {
            if ( pnCloud.UsedNode( j ) )
            {
                const vec3d& p = cp_vec[j];
                usedPts.push_back( MakePoint( p.x(), p.y(), p.z() ) );
            }
        }

        for ( int j = 0; j < npts; j++ )
        {
            pt_vec[j] = usedPts[ pnCloud.GetNodeUsedIndex( j ) ];
        }
    }
    else
    {
        for ( int j = 0; j < npts; j++ )
        {
            const vec3d& p = cp_vec[j];
            pt_vec[j] = MakePoint( p.x(), p.y(), p.z() );
        }
    }

    std::ostringstream point_ss;

    for ( int j = 0; j < npts; ++j )
    {
        point_ss << "#" << pt_vec[j]->GetFileId();

        if ( j < npts - 1 )
        {
            point_ss << ", ";
        }
    }

    curve->control_points_list_()->AddNode( new GenericAggrNode( point_ss.str().c_str() ) );

    SetKnots( curve, deg, break_vec );

    return curve;
}

void STEPutil::SetKnots( SdaiB_spline_curve_with_knots* curve, int deg, const vector < double > &break_vec )
{
    // Clamped at the ends, and a knot of multiplicity deg where segments meet
    int nbreak = (int)break_vec.size();

    for ( int i = 0; i < nbreak; i++ )
    {
        int mult = deg;
        if ( i == 0 || i == nbreak - 1 )
        {
            mult = deg + 1;
        }

        curve->knot_multiplicities_()->AddNode( new IntNode( mult ) );
        curve->knots_()->AddNode( new RealNode( break_vec[i] ) );
    }

    curve->knot_spec_( Knot_type__piecewise_bezier_knots );
}

SdaiPcurve* STEPutil::MakePCurve( SdaiSurface* surf, const vector < vec3d > &uv_vec, int deg, const vector < double > &break_vec )
{
    int npts = (int)uv_vec.size();

    SdaiB_spline_curve_with_knots* curve = (SdaiB_spline_curve_with_knots*)registry->ObjCreate( "B_SPLINE_CURVE_WITH_KNOTS" );
    instance_list->Append( (SDAI_Application_instance*)curve, completeSE );
    curve->name_( "''" );
    curve->degree_( deg );
    if ( deg == 1 )
    {
        curve->curve_form_( B_spline_curve_form__polyline_form );
    }
    else
    {
        curve->curve_form_( B_spline_curve_form__unspecified );
    }
    curve->closed_curve_( SDAI_LOGICAL( LFalse ) );
    curve->self_intersect_( SDAI_LOGICAL( LFalse ) );

    std::ostringstream point_ss;

    for ( int j = 0; j < npts; ++j )
    {
        SdaiCartesian_point* pt = MakePoint2D( uv_vec[j].x(), uv_vec[j].y() );
        point_ss << "#" << pt->GetFileId();

        if ( j < npts - 1 )
        {
            point_ss << ", ";
        }
    }

    curve->control_points_list_()->AddNode( new GenericAggrNode( point_ss.str().c_str() ) );

    SetKnots( curve, deg, break_vec );

    SdaiDefinitional_representation* rep = (SdaiDefinitional_representation*)registry->ObjCreate( "DEFINITIONAL_REPRESENTATION" );
    instance_list->Append( (SDAI_Application_instance*)rep, completeSE );
    rep->name_( "''" );
    rep->items_()->AddNode( new EntityNode( (SDAI_Application_instance*)curve ) );
    rep->context_of_items_( (SdaiRepresentation_context*)Parametric_Context() );

    SdaiPcurve* pcurve = (SdaiPcurve*)registry->ObjCreate( "PCURVE" );
    instance_list->Append( (SDAI_Application_instance*)pcurve, completeSE );
    pcurve->name_( "''" );
    pcurve->basis_surface_( surf );
    pcurve->reference_to_curve_( rep );

    return pcurve;
}

SdaiSurface_curve* STEPutil::MakeCurveOnSurfaces( SdaiCurve* curve, const vector < SdaiPcurve* > &pcurve_vec, const string& label )
{
    SdaiSurface_curve* scurve = (SdaiSurface_curve*)registry->ObjCreate( "SURFACE_CURVE" );
    instance_list->Append( (SDAI_Application_instance*)scurve, completeSE );

    if ( label.size() > 0 )
    {
        scurve->name_( STEPString( "SurfCurve_" + label ) );
    }
    else
    {
        scurve->name_( "''" );
    }

    scurve->curve_3d_( curve );

    std::ostringstream pc_ss;
    for ( size_t i = 0; i < pcurve_vec.size(); i++ )
    {
        pc_ss << "#" << pcurve_vec[i]->GetFileId();

        if ( i < pcurve_vec.size() - 1 )
        {
            pc_ss << ", ";
        }
    }
    scurve->associated_geometry_()->AddNode( new GenericAggrNode( pc_ss.str().c_str() ) );

    scurve->master_representation_( Preferred_surface_curve_representation__curve_3d );

    return scurve;
}

// A number as a STEP real, all its digits and its decimal point
static string STEPReal( double val )
{
    char str[64];
    snprintf( str, sizeof( str ), "%.17E", val );
    return string( str );
}

void STEPutil::MakeSurfaceCurve( const vector < vec3d > &cp_vec, int deg, const vector < double > &break_vec, const string& label,
                                 bool mergepnts, double merge_tol )
{
    // Check for closure (i.e. ellipse sub-surface)
    bool closed_curve = false;
    if ( dist( cp_vec.front(), cp_vec.back() ) < FLT_EPSILON )
    {
        closed_curve = true;
    }

    SdaiB_spline_curve_with_knots* curve = MakeCurve( cp_vec, deg, break_vec, label, closed_curve, mergepnts, merge_tol );

    // Identify the start and end control point node numbers
    string cp_vec_str;
    curve->control_points_list_()->asStr( cp_vec_str );
    cp_vec_str = cp_vec_str.substr( 1, cp_vec_str.size() - 2 ); // Remove parentheses
    std::stringstream cp_vec_ss( cp_vec_str );
    std::istream_iterator<std::string> begin( cp_vec_ss );
    std::istream_iterator<std::string> end;
    std::vector<std::string> cp_vec_str_vec( begin, end ); // Vector of strings for each control point node number (i.e "#1234,")

    // TODO: Identify the parent surface of the surface curve? -> bounded surface curve?

    // Create trimmed curve
    SdaiTrimmed_curve* trimmed_curve = (SdaiTrimmed_curve*)registry->ObjCreate( "TRIMMED_CURVE" );
    instance_list->Append( (SDAI_Application_instance*)trimmed_curve, completeSE );
    trimmed_curve->basis_curve_( curve );
    trimmed_curve->sense_agreement_( Boolean( true ) ); // TODO: Check this

    if ( label.size() > 0 )
    {
        trimmed_curve->name_( STEPString( "TrimSurf_" + label ) );
    }
    else
    {
        trimmed_curve->name_( "''" );
    }

    // Identify the start and end control points along with the parameterization (complete knot vector)
    std::ostringstream trim_1;
    trim_1 << cp_vec_str_vec.front() << "PARAMETER_VALUE(" << STEPReal( break_vec.front() ) << ")"; // Note, comma included in all elements of cp_vec_str_vec except the last
    trimmed_curve->trim_1_()->AddNode( new GenericAggrNode( trim_1.str().c_str() ) );
    std::ostringstream trim_2;

    trim_2 << cp_vec_str_vec.back() << ",PARAMETER_VALUE(" << STEPReal( break_vec.back() ) << ")";
    trimmed_curve->trim_2_()->AddNode( new GenericAggrNode( trim_2.str().c_str() ) );
    trimmed_curve->master_representation_( Trimming_preference::Trimming_preference__parameter );

    // Create geometric curve set
    SdaiGeometric_curve_set* curve_set = (SdaiGeometric_curve_set*)registry->ObjCreate( "GEOMETRIC_CURVE_SET" );
    instance_list->Append( (SDAI_Application_instance*)curve_set, completeSE );
    curve_set->name_( "''" );
    std::ostringstream node_str_start;
    node_str_start << "#" << trimmed_curve->GetFileId();
    curve_set->elements_()->AddNode( new GenericAggrNode( node_str_start.str().c_str() ) );

    // Geometrically bounded wireframe shape representation
    SdaiGeometrically_bounded_wireframe_shape_representation* shape_rep = (SdaiGeometrically_bounded_wireframe_shape_representation*)registry->ObjCreate( "GEOMETRICALLY_BOUNDED_WIREFRAME_SHAPE_REPRESENTATION" );
    instance_list->Append( (SDAI_Application_instance*)shape_rep, completeSE );
    shape_rep->name_( "''" );
    std::ostringstream node_str_end;
    SdaiAxis2_placement_3d* axis = DefaultAxis();
    node_str_end << "#" << axis->GetFileId();
    node_str_end << ",#" << curve_set->GetFileId();
    shape_rep->context_of_items_( (SdaiRepresentation_context*)context );
    shape_rep->items_()->AddNode( new GenericAggrNode( node_str_end.str().c_str() ) );

    // Shape definition representation
    SdaiShape_definition_representation* sdr = (SdaiShape_definition_representation*)registry->ObjCreate( "SHAPE_DEFINITION_REPRESENTATION" );
    instance_list->Append( (SDAI_Application_instance*)sdr, completeSE );
    sdr->definition_( pshape );
    sdr->used_representation_( shape_rep );
}

// The faces of a shell as a STEP list
static string FaceList( const vector < SdaiAdvanced_face* > &face_vec )
{
    std::ostringstream ss;

    for ( size_t i = 0; i < face_vec.size(); i++ )
    {
        ss << "#" << face_vec[i]->GetFileId();

        if ( i < face_vec.size() - 1 )
        {
            ss << ", ";
        }
    }
    return ss.str();
}

void STEPutil::RepresentBREPSolid( const vector < vector < SdaiAdvanced_face* > > &adv_vec, const vector < bool > &closed_vec,
                                   const string& label )
{
    vector < SdaiManifold_solid_brep* > brep_vec;
    vector < vector < SdaiAdvanced_face* > > open_vec;

    for ( size_t j = 0; j < adv_vec.size(); j++ )
    {
        if ( adv_vec[j].empty() )
        {
            continue;
        }

        if ( !closed_vec[j] )
        {
            open_vec.push_back( adv_vec[j] );
            continue;
        }

        SdaiClosed_shell* shell = (SdaiClosed_shell*)registry->ObjCreate( "CLOSED_SHELL" );
        instance_list->Append( (SDAI_Application_instance*)shell, completeSE );
        shell->name_( "''" );
        shell->cfs_faces_()->AddNode( new GenericAggrNode( FaceList( adv_vec[j] ).c_str() ) );

        SdaiManifold_solid_brep* brep = (SdaiManifold_solid_brep*)registry->ObjCreate( "MANIFOLD_SOLID_BREP" );
        instance_list->Append( (SDAI_Application_instance*)brep, completeSE );
        brep->name_( "''" );
        brep->outer_( shell );
        brep_vec.push_back( brep );
    }

    // What bounds no solid is written as a surface model beside the solids
    if ( !open_vec.empty() )
    {
        RepresentManifoldShell( open_vec, vector < bool > ( open_vec.size(), false ), label );
    }

    if ( brep_vec.empty() )
    {
        return;
    }

    std::ostringstream brep_ss;
    for ( size_t i = 0; i < brep_vec.size(); i++ )
    {
        brep_ss << "#" << brep_vec[i]->GetFileId();

        if ( i < brep_vec.size() - 1 )
        {
            brep_ss << ", ";
        }
    }

    SdaiAdvanced_brep_shape_representation* adv_brep = (SdaiAdvanced_brep_shape_representation*)registry->ObjCreate( "ADVANCED_BREP_SHAPE_REPRESENTATION" );
    instance_list->Append( (SDAI_Application_instance*)adv_brep, completeSE );
    adv_brep->context_of_items_( (SdaiRepresentation_context*)context );
    adv_brep->items_()->AddNode( new GenericAggrNode( brep_ss.str().c_str() ) );

    if ( label.size() > 0 )
    {
        adv_brep->name_( STEPString( "BREP_" + label ) );
    }
    else
    {
        adv_brep->name_( "''" );
    }

    SdaiShape_definition_representation* shape_def_rep = (SdaiShape_definition_representation*)registry->ObjCreate( "SHAPE_DEFINITION_REPRESENTATION" );
    instance_list->Append( (SDAI_Application_instance*)shape_def_rep, completeSE );
    shape_def_rep->definition_( pshape );
    shape_def_rep->used_representation_( adv_brep );
}

void STEPutil::RepresentManifoldShell( const vector < vector < SdaiAdvanced_face* > > &adv_vec, const vector < bool > &closed_vec,
                                       const string& label )
{
    vector < SdaiConnected_face_set* > shell_vec;

    for ( size_t j = 0; j < adv_vec.size(); j++ )
    {
        if ( adv_vec[j].empty() )
        {
            continue;
        }

        SdaiConnected_face_set* shell = nullptr;
        if ( closed_vec[j] )
        {
            shell = (SdaiConnected_face_set*)registry->ObjCreate( "CLOSED_SHELL" );
        }
        else
        {
            shell = (SdaiConnected_face_set*)registry->ObjCreate( "OPEN_SHELL" );
        }
        instance_list->Append( (SDAI_Application_instance*)shell, completeSE );
        shell->name_( "''" );
        shell->cfs_faces_()->AddNode( new GenericAggrNode( FaceList( adv_vec[j] ).c_str() ) );

        shell_vec.push_back( shell );
    }

    if ( shell_vec.empty() )
    {
        return;
    }

    SdaiShell_based_surface_model* shell_surf = (SdaiShell_based_surface_model*)registry->ObjCreate( "SHELL_BASED_SURFACE_MODEL" );
    instance_list->Append( (SDAI_Application_instance*)shell_surf, completeSE );
    shell_surf->name_( "''" );

    std::ostringstream shell_ss;

    for ( size_t i = 0; i < shell_vec.size(); i++ )
    {
        shell_ss << "#" << shell_vec[i]->GetFileId();

        if ( i < shell_vec.size() - 1 )
        {
            shell_ss << ", ";
        }
    }
    shell_surf->sbsm_boundary_()->AddNode( new GenericAggrNode( shell_ss.str().c_str() ) );

    SdaiManifold_surface_shape_representation* man_surf = (SdaiManifold_surface_shape_representation*)registry->ObjCreate( "MANIFOLD_SURFACE_SHAPE_REPRESENTATION" );
    instance_list->Append( (SDAI_Application_instance*)man_surf, completeSE );
    man_surf->context_of_items_( (SdaiRepresentation_context*)context );

    std::ostringstream man_ss;
    man_ss << "#" << shell_surf->GetFileId() << ",";

    if ( label.size() > 0 )
    {
        man_surf->name_( STEPString( "ManShell_" + label ) );
    }
    else
    {
        man_surf->name_( "''" );
    }

    SdaiCartesian_point* origin2 = MakePoint( 0.0, 0.0, 0.0 );
    SdaiDirection* axis2 = MakeDirection( 0.0, 0.0, 1.0 );
    SdaiDirection* refd2 = MakeDirection( 1.0, 0.0, 0.0 );

    SdaiAxis2_placement_3d* placement2 = (SdaiAxis2_placement_3d*)registry->ObjCreate( "AXIS2_PLACEMENT_3D" );
    placement2->name_( "''" );
    placement2->location_( origin2 );
    placement2->axis_( axis2 );
    placement2->ref_direction_( refd2 );
    instance_list->Append( (SDAI_Application_instance*)placement2, completeSE );

    man_ss << "#" << placement2->GetFileId();

    man_surf->items_()->AddNode( new GenericAggrNode( man_ss.str().c_str() ) );

    SdaiShape_definition_representation* shape_def_rep = (SdaiShape_definition_representation*)registry->ObjCreate( "SHAPE_DEFINITION_REPRESENTATION" );
    instance_list->Append( (SDAI_Application_instance*)shape_def_rep, completeSE );
    shape_def_rep->definition_( pshape );
    shape_def_rep->used_representation_( man_surf );
}

void STEPutil::RepresentUntrimmedSurfs( const vector < SdaiB_spline_surface_with_knots* > &surf_vec, const string& label )
{
    SdaiGeometric_set* gset = (SdaiGeometric_set*)registry->ObjCreate( "GEOMETRIC_SET" );
    instance_list->Append( (SDAI_Application_instance*)gset, completeSE );
    gset->name_( STEPString( label ) );

    for ( int i = 0; i < surf_vec.size(); ++i )
    {
        gset->elements_()->AddNode( new EntityNode( (SDAI_Application_instance*)surf_vec[i] ) );
    }

    SdaiGeometrically_bounded_surface_shape_representation* gbshape = (SdaiGeometrically_bounded_surface_shape_representation*)registry->ObjCreate( "GEOMETRICALLY_BOUNDED_SURFACE_SHAPE_REPRESENTATION" );
    instance_list->Append( (SDAI_Application_instance*)gbshape, completeSE );
    gbshape->name_( "''" );
    gbshape->context_of_items_( (SdaiRepresentation_context*)context );
    gbshape->items_()->AddNode( new EntityNode( (SDAI_Application_instance*)gset ) );

    SdaiShape_representation_relationship* shapereprelay = (SdaiShape_representation_relationship*)registry->ObjCreate( "SHAPE_REPRESENTATION_RELATIONSHIP" );
    instance_list->Append( (SDAI_Application_instance*)shapereprelay, completeSE );
    shapereprelay->name_( "''" );
    shapereprelay->description_( "''" );
    shapereprelay->rep_1_( shape_rep );
    shapereprelay->rep_2_( gbshape );
}

//===================================================================//
//=================        IGES Functions         ===================//
//===================================================================//

IGESutil::IGESutil( const int& len_unit )
{
    switch ( len_unit )
    {
        case vsp::LEN_CM:
            model.SetUnitsFlag( UNIT_CENTIMETER );
            break;
        case vsp::LEN_M:
            model.SetUnitsFlag( UNIT_METER );
            break;
        case vsp::LEN_MM:
            model.SetUnitsFlag( UNIT_MM );
            break;
        case vsp::LEN_IN:
            model.SetUnitsFlag( UNIT_IN );
            break;
        case vsp::LEN_FT:
            model.SetUnitsFlag( UNIT_FOOT );
            break;
    }

    model.SetNativeSystemID( VSPVERSION4 );
}

IGESutil::~IGESutil()
{
}

void IGESutil::WriteFile( const string &fname, const bool overwrite )
{
    string path, file;
    GetPathFile( fname, path, file );

    // The product is the file written, without its extension
    string product = GetBasename( file );
    model.SetProductID_SendingSystem( product.c_str() );
    model.SetProductID_ReceivingSystem( product.c_str() );

    model.Write( fname.c_str(), overwrite );
}

DLL_IGES_ENTITY_128 IGESutil::MakeSurf( piecewise_surface_type& s, const string& label )
{
    vector< vector< int > > ptindxs;
    vector< vec3d > allPntVec;

    piecewise_surface_type::index_type nupatch, nvpatch;
    piecewise_surface_type::index_type maxu, maxv;
    piecewise_surface_type::index_type nupts, nvpts;

    ExtractCPts( s, ptindxs, allPntVec, maxu, maxv, nupatch, nvpatch, nupts, nvpts );

    DLL_IGES_ENTITY_128 isurf( model, true );

    if ( label.size() > 0 )
    {
        AddLabel( isurf, ( "Surf_" + label ) );
    }

    // Identify coefficient and knot vectors
    vector < double > coeff( nupts * nvpts * 3 );

    int icoeff = 0;
    for ( int v = 0; v < nvpts; v++ )
    {
        for ( int n = 0; n < nupts; ++n )
        {
            int pindx = ptindxs[n][v];
            vec3d pt = allPntVec[pindx];

            for ( int k = 0; k < 3; k++ )
            {
                coeff[icoeff] = pt.v[k];
                icoeff++;
            }
        }
    }

    // The knots are the surface's own parameters, so a point has the same (u, v) in the file
    vector < double > upmap, vpmap;
    s.get_pmap_uv( upmap, vpmap );

    vector< double > knotu, knotv;

    IGESKnots( maxu, upmap, knotu );
    IGESKnots( maxv, vpmap, knotv );

    if ( !isurf.SetNURBSData( nupts, nvpts, maxu + 1, maxv + 1,
                              knotu.data(), knotv.data(), coeff.data(),
                              false, false, false,
                              knotu[0], knotu.back(), knotv[0], knotv.back() ) )
    {
        model.DelEntity( &isurf );
    }

    return isurf;
}

DLL_IGES_ENTITY_144 IGESutil::MakeLoop( DLL_IGES_ENTITY_128& parent_surf, const vector < DLL_IGES_ENTITY_126* > &nurbs_vec,
                                        const vector < DLL_IGES_ENTITY_126* > &uv_vec, CURVE_CREATION creation, const string& label )
{
    // Create the Trimmed Parametric Surface (TPS)
    DLL_IGES_ENTITY_144 trim_surf( model, true );

    // Define the 1st surface boundary
    DLL_IGES_ENTITY_142 bound = MakeBound( parent_surf, nurbs_vec, uv_vec, creation, label );

    if ( !trim_surf.SetBoundCurve( bound ) )
    {
        printf( "Error: IGES boundary %s could not bound its surface, which is left out\n", label.c_str() );
        model.DelEntity( &trim_surf );
        return DLL_IGES_ENTITY_144( model, false );
    }

    trim_surf.SetSurface( parent_surf );

    AddLabel( trim_surf, ( "TrimSurf_" + label ).c_str() );

    return trim_surf;
}

void IGESutil::MakeCutout( DLL_IGES_ENTITY_128& parent_surf, DLL_IGES_ENTITY_144& trimmed_surf, const vector < DLL_IGES_ENTITY_126* > &nurbs_vec,
                           const vector < DLL_IGES_ENTITY_126* > &uv_vec, CURVE_CREATION creation, const string& label )
{
    // Define the hole's boundary
    DLL_IGES_ENTITY_142 bound = MakeBound( parent_surf, nurbs_vec, uv_vec, creation, label );

    // The surface stands without the hole rather than not at all
    if ( !trimmed_surf.AddCutout( bound ) )
    {
        printf( "Error: IGES hole %s could not be cut from its surface\n", label.c_str() );
    }
}

DLL_IGES_ENTITY_126 IGESutil::MakeCurve( const vector < vec3d > &cp_vec, int deg, const vector < double > &break_vec, const string& label )
{
    int npts = (int)cp_vec.size();

    vector< double > coeff( npts * 3 );

    int icoeff = 0;
    for ( int n = 0; n < npts; ++n )
    {
        vec3d pt = cp_vec[n];

        for ( int k = 0; k < 3; k++ )
        {
            coeff[icoeff] = pt.v[k];
            icoeff++;
        }
    }

    // Get knot vector
    vector< double > knot;
    int order = deg + 1;

    IGESKnots( deg, break_vec, knot );

    // Create a NURBS curve to add to the
    DLL_IGES_ENTITY_126 nc( model, true );
    if ( !nc.SetNURBSData( npts, order, knot.data(),
                           coeff.data(), false, knot[0], knot.back() ) )
    {
        printf( "Error: IGES curve %s could not be written\n", label.c_str() );
        model.DelEntity( &nc );
        return nc;
    }

    // Every curve is drawn in one custom color (magenta)
    if ( !curve_color )
    {
        curve_color.reset( new DLL_IGES_ENTITY_314( model, true ) );
        curve_color->SetColor( 100.0, 0.0, 100.0 );
    }
    nc.SetColor( *curve_color );

    if ( label.size() > 0 )
    {
        AddLabel( nc, ( "Curve_" + label ).c_str() );
    }

    return nc;
}

DLL_IGES_ENTITY_126 IGESutil::MakeCurve2D( const vector < vec3d > &uv_vec, int deg, const vector < double > &break_vec )
{
    int npts = (int)uv_vec.size();

    vector< double > coeff( npts * 3 );

    for ( int n = 0; n < npts; ++n )
    {
        coeff[3 * n] = uv_vec[n].x();
        coeff[3 * n + 1] = uv_vec[n].y();
        coeff[3 * n + 2] = 0.0;
    }

    vector< double > knot;
    IGESKnots( deg, break_vec, knot );

    DLL_IGES_ENTITY_126 nc( model, true );
    if ( !nc.SetNURBSData( npts, deg + 1, knot.data(), coeff.data(), false, knot[0], knot.back() ) )
    {
        printf( "Error: IGES parameter space curve could not be written\n" );
        model.DelEntity( &nc );
        return nc;
    }

    nc.SetEntityUse( STAT_USE_2D_PARAMETRIC );

    return nc;
}

DLL_IGES_ENTITY_142 IGESutil::MakeBound( DLL_IGES_ENTITY_128& parent_surf, const vector < DLL_IGES_ENTITY_126* > &nurbs_vec,
                                         const vector < DLL_IGES_ENTITY_126* > &uv_vec, CURVE_CREATION creation, const string& label )
{
    // Create a compound curve.  A curve it will not take is left out of the boundary, and
    // reported, but stays in the file.
    DLL_IGES_ENTITY_102 compound( model, true );

    for ( size_t i = 0; i < nurbs_vec.size(); i++ )
    {
        if ( !compound.AddSegment( *nurbs_vec[i] ) )
        {
            printf( "Error: IGES boundary %s is missing a curve\n", label.c_str() );
        }
    }

    // The boundary in model space
    DLL_IGES_ENTITY_142 bound( model, true );
    bound.SetModelSpaceBound( compound );
    bound.SetCurveCreationFlag( creation );
    bound.SetCurvePreference( BOUND_PREF_MODELSPACE );
    bound.SetSurface( parent_surf );

    // The same boundary in the surface's parameters, held to the same tolerance, so neither is
    // preferred
    if ( !uv_vec.empty() )
    {
        DLL_IGES_ENTITY_102 uv_compound( model, true );
        uv_compound.SetEntityUse( STAT_USE_2D_PARAMETRIC );

        for ( size_t i = 0; i < uv_vec.size(); i++ )
        {
            if ( !uv_compound.AddSegment( *uv_vec[i] ) )
            {
                printf( "Error: IGES boundary %s is missing a parameter space curve\n", label.c_str() );
            }
        }

        bound.SetParameterSpaceBound( uv_compound );
        bound.SetCurvePreference( BOUND_PREF_ANY );
    }

    if ( label.size() > 0 )
    {
        AddLabel( compound, ( "Compound_" + label ).c_str() );
        AddLabel( bound, ( "Bound_" + label ).c_str() );
    }

    return bound;
}

void IGESutil::AddLabel( DLL_IGES_ENTITY& entity, const string& label )
{
    DLL_IGES_ENTITY_406 e406( model, true );
    if ( !e406.SetProperty_Name( label.c_str() ) )
    {
        printf( "Warning: Failed to Set IGES Property Name\n" );
    }
    entity.AddOptionalEntity( e406.GetRawPtr() );
    e406.Detach();
}

void IGESutil::IGESKnots( int deg, const vector < double > &break_vec, vector< double >& knot )
{
    knot.clear();

    int nbreak = (int)break_vec.size();

    for ( int i = 0; i < nbreak; i++ )
    {
        int mult = deg;
        if ( i == 0 || i == nbreak - 1 )
        {
            mult = deg + 1;
        }

        for ( int j = 0; j < mult; j++ )
        {
            knot.push_back( break_vec[i] );
        }
    }
}

//===================================================================//
//==============       General CAD Functions         ================//
//===================================================================//

void ExtractCPts( piecewise_surface_type& s, vector< vector< int > >& ptindxs, vector< vec3d >& allPntVec,
                  piecewise_surface_type::index_type& maxu, piecewise_surface_type::index_type& maxv,
                  piecewise_surface_type::index_type& nupatch, piecewise_surface_type::index_type& nvpatch,
                  piecewise_surface_type::index_type& nupts, piecewise_surface_type::index_type& nvpts )
{
    piecewise_surface_type::index_type minu, minv;
    piecewise_surface_type::index_type ip, jp;

    nupatch = s.number_u_patches();
    nvpatch = s.number_v_patches();

    s.degree_u( minu, maxu );
    s.degree_v( minv, maxv );

    nupts = nupatch * maxu + 1;
    nvpts = nvpatch * maxv + 1;

    ptindxs.resize( nupts );
    for ( int i = 0; i < nupts; ++i )
    {
        ptindxs[i].resize( nvpts );
    }

    allPntVec.clear();
    allPntVec.reserve( nupts * nvpts );

    for ( ip = 0; ip < nupatch; ++ip )
    {
        for ( jp = 0; jp < nvpatch; ++jp )
        {
            surface_patch_type::index_type icp, jcp;
            surface_patch_type::index_type ilim = maxu;
            surface_patch_type::index_type jlim = maxv;

            surface_patch_type* patch = s.get_patch( ip, jp );

            patch->promote_u_to( maxu );
            patch->promote_v_to( maxv );

            if ( ip == nupatch - 1 ) // Last u patch
            {
                ilim = maxu + 1;
            }

            if ( jp == nvpatch - 1 ) // Last u patch
            {
                jlim = maxv + 1;
            }

            for ( icp = 0; icp < ilim; ++icp )
            {
                for ( jcp = 0; jcp < jlim; ++jcp )
                {
                    surface_patch_type::point_type p = patch->get_control_point( icp, jcp );
                    ptindxs[ip * maxu + icp][jp * maxv + jcp] = allPntVec.size();
                    allPntVec.emplace_back( vec3d( p[0], p[1], p[2] ) );
                }
            }
        }
    }
}
