//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstdarg>

#include "delabella.h"

struct dba_point
{
    double x, y;
};

struct dba_edge
{
    int a, b;
};

struct Face
{
    int v[3];
    static int cmp(const void* a, const void* b)
    {
        const Face* l = (const Face*)a;
        const Face* r = (const Face*)b;
        for (int i=0; i<3; i++)
        {
            int q = l->v[i] - r->v[i];
            if (q)
                return q;
        }
        return 0;
    }
};

int dba_errlog( void* stream, const char* fmt, ...)
{
    va_list arg;
    va_start(arg,fmt);
    int ret = vfprintf((FILE*)stream, fmt, arg);
    va_end(arg);
    //fflush((FILE*)stream);
    return ret;
}

int main( int argc, char* argv[] )
{
    FILE *fp = nullptr;

    if (argc<2)
    {
        printf( "No input given.\n" );
        exit( 1 );
    }

    fp = fopen( argv[1], "r" );

    if ( !fp )
    {
        printf( "File not found.\n" );
        exit( 1 );
    }

    // Read input file.
    int npt;
    if ( fscanf( fp, "%d", &npt ) != 1 )
    {
        printf( "Bad input file.\n" );
        exit( 1 );
    }

    dba_point* cloud = new dba_point[npt];

    for ( int j = 0; j < npt; j++ )
    {
        int indx;
        if ( fscanf( fp, "%d %lf %lf", &indx, &(cloud[ j ].x), &(cloud[ j ].y) ) != 3 )
        {
            printf( "Bad input file.\n" );
            exit( 1 );
        }
    }

    int nedg;
    if ( fscanf( fp, "%d", &nedg ) != 1 )
    {
        printf( "Bad input file.\n" );
        exit( 1 );
    }

    dba_edge* bounds = new dba_edge[nedg];

    for ( int i = 0 ; i < nedg ; i++ )
    {
        int indx;
        if ( fscanf( fp, "%d %d %d", &indx, &(bounds[i].a), &(bounds[i].b) ) != 3 )
        {
            printf( "Bad input file.\n" );
            exit( 1 );
        }
    }

    char buff[256];
    if ( fscanf( fp, "%255s", buff ) != 1 )
    {
        printf( "Bad input file.\n" );
        exit( 1 );
    }

    int ntDLB;
    if ( fscanf( fp, "%d", &ntDLB ) != 1 )
    {
        printf( "Bad input file.\n" );
        exit( 1 );
    }

    Face* tDLB = new Face[ntDLB];
    for ( int i = 0 ; i < ntDLB ; i++ )
    {
        int indx;
        if ( fscanf( fp, "%d %d %d %d", &indx, &(tDLB[i].v[0]), &(tDLB[i].v[1]), &(tDLB[i].v[2]) ) != 4 )
        {
            printf( "Bad input file.\n" );
            exit( 1 );
        }
    }

    if ( fscanf( fp, "%255s", buff ) != 1 )
    {
        printf( "Bad input file.\n" );
        exit( 1 );
    }

    int ntTRI;
    if ( fscanf( fp, "%d", &ntTRI ) != 1 )
    {
        printf( "Bad input file.\n" );
        exit( 1 );
    }

    Face* tTRI = new Face[ntTRI];
    for ( int i = 0 ; i < ntTRI ; i++ )
    {
        int indx;
        if ( fscanf( fp, "%d %d %d %d", &indx, &(tTRI[i].v[0]), &(tTRI[i].v[1]), &(tTRI[i].v[2]) ) != 4 )
        {
            printf( "Bad input file.\n" );
            exit( 1 );
        }
    }
    fclose( fp );

    // Echo input file to verify read success.
    printf( "%d\n", npt );
    for ( int j = 0; j < npt; j++ )
    {
        printf( "%d %.18e %.18e\n", j, cloud[ j ].x, cloud[ j ].y );
    }
    printf( "%d\n", nedg );
    for ( int i = 0 ; i < ( int )nedg ; i++ )
    {
        printf( "%d %d %d\n", i, bounds[i].a, bounds[i].b );
    }

    printf( "DLB\n" );
    printf( "%d\n", ntDLB );
    for ( int i = 0; i < ntDLB; i++ )
    {
        printf( "%d %d %d %d\n", i, tDLB[i].v[0], tDLB[i].v[1], tDLB[i].v[2] );
    }

    printf( "TRI\n" );
    printf( "%d\n", ntTRI );
    for ( int i = 0; i < ntTRI; i++ )
    {
        printf( "%d %d %d %d\n", i, tTRI[i].v[0], tTRI[i].v[1], tTRI[i].v[2] );
    }
    printf( "\n" );

    // Process points
    IDelaBella2 < double > * idb = IDelaBella2 < double > ::Create();
    idb->SetErrLog( dba_errlog, stdout );

    printf( "Triangulate\n" );

    int verts = idb->Triangulate( npt, &cloud->x, &cloud->y, sizeof( dba_point ) );

    if ( verts > 0 )
    {
        printf( "ConstrainEdges\n" );

        idb->ConstrainEdges( nedg, &bounds->a, &bounds->b, sizeof( dba_edge ) );

        printf( "Removing constrained ears\n" );

        /*
        // concyclic checking ...
        int polys = idb->GetNumPolygons();
        assert(polys == idb->Polygonize());
        */

        int tris = idb->FloodFill(false, 0);

        printf( "Done\n" );

        const IDelaBella2<double>::Simplex* dela = idb->GetFirstDelaunaySimplex();

        assert(tris <= 1000);
        Face t[1000];

        for ( int i = 0; i < tris; i++ )
        {
            Face face;

            for ( int j = 0; j < 3; j++ )
            {
                if ( dela->v[ j ]->i >= npt || dela->v[ j ]->i < 0 )
                {
                    printf( "Invalid index.\n" );
                }

                // flip CW->CCW
                // face.v[2-j] = dela->v[j]->i;

                // no flip
                face.v[j] = dela->v[j]->i;
            }

            // make lowest index first, keep direction

            int min_i = 0;
            if (face.v[1] < face.v[min_i])
                min_i = 1;
            if (face.v[2] < face.v[min_i])
                min_i = 2;

            t[i].v[0] = face.v[(min_i+0)%3];
            t[i].v[1] = face.v[(min_i+1)%3];
            t[i].v[2] = face.v[(min_i+2)%3];

            dela = dela->next;
        }

        // sort faces by smaller indices
        qsort(t, tris, sizeof(Face), Face::cmp);

        FILE* o = 0;
        if (argc>2)
        {
            o = fopen(argv[2],"w");
            if (!o)
                printf("Can't open out file\n");
        }

        printf("%d\n", tris);
        if (o)
            fprintf(o,"%d\n", tris);

        for (int i=0; i<tris; i++)
        {
            printf("%d %d %d %d\n", i, t[i].v[0],t[i].v[1],t[i].v[2]);
            if (o)
                fprintf(o,"%d %d %d %d\n", i, t[i].v[0],t[i].v[1],t[i].v[2]);
        }

        if (o)
            fclose(o);


        bool matchDLB = true;
        if ( ntDLB == tris )
        {
            for ( int i = 0; i < tris; i++ )
            {
                for ( int j = 0; j < 3; j++ )
                {
                    if ( t[ i ].v[ j ] != tDLB[ i ].v[ j ] )
                    {
                        matchDLB = false;
                    }
                }
            }
        }
        else
        {
            matchDLB = false;
        }

        bool matchTRI = true;
        if ( ntTRI == tris )
        {
            for ( int i = 0; i < tris; i++ )
            {
                for ( int j = 0; j < 3; j++ )
                {
                    if ( t[ i ].v[ j ] != tTRI[ i ].v[ j ] )
                    {
                        matchTRI = false;
                    }
                }
            }
        }
        else
        {
            matchTRI = false;
        }

        if ( matchDLB )
        {
            printf( "Result matches stored DLB result.\n" );
        }
        else
        {
            printf( "Result does not match stored DLB result.\n" );
        }

        if ( matchTRI )
        {
            printf( "Result matches stored TRI result.\n" );
        }
        else
        {
            printf( "Result does not match stored TRI result.\n" );
        }

    }
    else
    {
        printf( "DLB Error! %d\n", verts );
    }

    delete[] cloud;
    delete[] bounds;
    delete[] tDLB;
    delete[] tTRI;

    idb->Destroy();

    return 0;
}
