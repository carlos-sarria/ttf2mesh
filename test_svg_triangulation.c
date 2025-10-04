/*
 * Test program for SVG path triangulation using ttf2mesh
 * 
 * This program demonstrates the new SVG triangulation functionality
 * added to ttf2mesh library.
 */

#include "ttf2mesh.h"
#include <stdio.h>
#include <stdlib.h>

void print_result_code(int result) {
    const char* msg;
    switch (result) {
        case TTF_DONE: msg = "TTF_DONE"; break;
        case TTF_ERR_NOMEM: msg = "TTF_ERR_NOMEM (out of memory)"; break;
        case TTF_ERR_SIZE: msg = "TTF_ERR_SIZE (file too large)"; break;
        case TTF_ERR_OPEN: msg = "TTF_ERR_OPEN (cannot open file)"; break;
        case TTF_ERR_VER: msg = "TTF_ERR_VER (unsupported version)"; break;
        case TTF_ERR_FMT: msg = "TTF_ERR_FMT (invalid format)"; break;
        case TTF_ERR_NOTAB: msg = "TTF_ERR_NOTAB (missing required table)"; break;
        case TTF_ERR_CSUM: msg = "TTF_ERR_CSUM (invalid checksum)"; break;
        case TTF_ERR_UTAB: msg = "TTF_ERR_UTAB (unsupported table format)"; break;
        case TTF_ERR_MESHER: msg = "TTF_ERR_MESHER (meshing failed)"; break;
        case TTF_ERR_NO_OUTLINE: msg = "TTF_ERR_NO_OUTLINE (no outline data)"; break;
        case TTF_ERR_WRITING: msg = "TTF_ERR_WRITING (error writing file)"; break;
        default: msg = "UNKNOWN ERROR"; break;
    }
    printf("  Result: %s (%d)\n", msg, result);
}

void test_svg_path_string() {
    printf("\n=== Test 1: Parse simple SVG path string ===\n");
    
    const char* simple_path = "M 100,100 L 200,100 L 200,200 L 100,200 Z";
    printf("Path: %s\n", simple_path);
    
    ttf_svg_path_t* svg_path = NULL;
    int result = ttf_svg_parse_path(simple_path, &svg_path);
    print_result_code(result);
    
    if (result == TTF_DONE && svg_path) {
        printf("  Success!\n");
        printf("  Number of contours: %d\n", svg_path->ncontours);
        printf("  Bounds: [%.2f, %.2f, %.2f, %.2f]\n", 
               svg_path->bounds[0], svg_path->bounds[1], 
               svg_path->bounds[2], svg_path->bounds[3]);
        
        // Try to triangulate it
        ttf_mesh_t* mesh = NULL;
        result = ttf_svg2mesh(svg_path, &mesh, TTF_QUALITY_NORMAL, TTF_FEATURES_DFLT);
        print_result_code(result);
        
        if (result == TTF_DONE && mesh) {
            printf("  Triangulation successful!\n");
            printf("  Vertices: %d\n", mesh->nvert);
            printf("  Faces (triangles): %d\n", mesh->nfaces);
            
            // Print first few vertices
            printf("  First 3 vertices:\n");
            for (int i = 0; i < 3 && i < mesh->nvert; i++) {
                printf("    v%d: (%.2f, %.2f)\n", i, mesh->vert[i].x, mesh->vert[i].y);
            }
            
            // Print first face
            if (mesh->nfaces > 0) {
                printf("  First triangle: v%d, v%d, v%d\n",
                       mesh->faces[0].v1, mesh->faces[0].v2, mesh->faces[0].v3);
            }
            
            ttf_free_mesh(mesh);
        }
        
        ttf_free_svg_path(svg_path);
    }
}

void test_svg_with_curves() {
    printf("\n=== Test 2: Parse SVG path with quadratic Bezier curve ===\n");
    
    const char* curve_path = "M 50,100 Q 100,50 150,100 T 250,100";
    printf("Path: %s\n", curve_path);
    
    ttf_svg_path_t* svg_path = NULL;
    int result = ttf_svg_parse_path(curve_path, &svg_path);
    print_result_code(result);
    
    if (result == TTF_DONE && svg_path) {
        printf("  Success!\n");
        printf("  Number of contours: %d\n", svg_path->ncontours);
        
        // Try to triangulate it
        ttf_mesh_t* mesh = NULL;
        result = ttf_svg2mesh(svg_path, &mesh, TTF_QUALITY_HIGH, TTF_FEATURES_DFLT);
        print_result_code(result);
        
        if (result == TTF_DONE && mesh) {
            printf("  Triangulation successful!\n");
            printf("  Vertices: %d\n", mesh->nvert);
            printf("  Faces (triangles): %d\n", mesh->nfaces);
            ttf_free_mesh(mesh);
        }
        
        ttf_free_svg_path(svg_path);
    }
}

void test_svg_file() {
    printf("\n=== Test 3: Parse flashlight.svg file ===\n");
    
    const char* svg_filename = "assets/flashlight.svg";
    printf("Loading: %s\n", svg_filename);
    
    ttf_svg_path_t* svg_path = NULL;
    int result = ttf_svg_parse_file(svg_filename, &svg_path);
    print_result_code(result);
    
    if (result == TTF_DONE && svg_path) {
        printf("  Success!\n");
        printf("  Number of contours: %d\n", svg_path->ncontours);
        printf("  Bounds: [%.2f, %.2f, %.2f, %.2f]\n", 
               svg_path->bounds[0], svg_path->bounds[1], 
               svg_path->bounds[2], svg_path->bounds[3]);
        printf("  Width: %.2f, Height: %.2f\n",
               svg_path->bounds[2] - svg_path->bounds[0],
               svg_path->bounds[3] - svg_path->bounds[1]);
        
        // Try to triangulate it
        printf("\nTriangulating with quality=NORMAL...\n");
        ttf_mesh_t* mesh = NULL;
        result = ttf_svg2mesh(svg_path, &mesh, TTF_QUALITY_NORMAL, TTF_FEATURES_DFLT);
        print_result_code(result);
        
        if (result == TTF_DONE && mesh) {
            printf("  Triangulation successful!\n");
            printf("  Vertices: %d\n", mesh->nvert);
            printf("  Faces (triangles): %d\n", mesh->nfaces);
            
            // Calculate some statistics
            float min_x = mesh->vert[0].x, max_x = mesh->vert[0].x;
            float min_y = mesh->vert[0].y, max_y = mesh->vert[0].y;
            for (int i = 1; i < mesh->nvert; i++) {
                if (mesh->vert[i].x < min_x) min_x = mesh->vert[i].x;
                if (mesh->vert[i].x > max_x) max_x = mesh->vert[i].x;
                if (mesh->vert[i].y < min_y) min_y = mesh->vert[i].y;
                if (mesh->vert[i].y > max_y) max_y = mesh->vert[i].y;
            }
            printf("  Mesh bounds: [%.2f, %.2f, %.2f, %.2f]\n", 
                   min_x, min_y, max_x, max_y);
            
            ttf_free_mesh(mesh);
        }
        
        // Try 3D mesh generation
        printf("\nGenerating 3D mesh with depth=10.0...\n");
        ttf_mesh3d_t* mesh3d = NULL;
        result = ttf_svg2mesh3d(svg_path, &mesh3d, TTF_QUALITY_NORMAL, TTF_FEATURES_DFLT, 10.0f);
        print_result_code(result);
        
        if (result == TTF_DONE && mesh3d) {
            printf("  3D mesh generation successful!\n");
            printf("  Vertices: %d\n", mesh3d->nvert);
            printf("  Faces (triangles): %d\n", mesh3d->nfaces);
            
            // Show first vertex front and back
            if (mesh3d->nvert > 0) {
                printf("  First vertex (front): (%.2f, %.2f, %.2f)\n",
                       mesh3d->vert[0].x, mesh3d->vert[0].y, mesh3d->vert[0].z);
            }
            if (mesh3d->nvert > 1) {
                int back_idx = mesh3d->nvert / 2;
                printf("  First vertex (back):  (%.2f, %.2f, %.2f)\n",
                       mesh3d->vert[back_idx].x, mesh3d->vert[back_idx].y, mesh3d->vert[back_idx].z);
            }
            
            ttf_free_mesh3d(mesh3d);
        }
        
        ttf_free_svg_path(svg_path);
    } else {
        printf("  Failed to load SVG file!\n");
        printf("  Note: Make sure flashlight.svg exists in assets/ directory\n");
    }
}

void test_complex_svg_commands() {
    printf("\n=== Test 4: Test various SVG path commands ===\n");
    
    const char* complex_path = "M 50,50 L 100,50 H 150 V 100 L 150,150 C 150,175 125,200 100,200 S 50,175 50,150 Z";
    printf("Path (with H, V, C, S commands): %s\n", complex_path);
    
    ttf_svg_path_t* svg_path = NULL;
    int result = ttf_svg_parse_path(complex_path, &svg_path);
    print_result_code(result);
    
    if (result == TTF_DONE && svg_path) {
        printf("  Success! Complex path parsed correctly.\n");
        printf("  Number of contours: %d\n", svg_path->ncontours);
        
        ttf_mesh_t* mesh = NULL;
        result = ttf_svg2mesh(svg_path, &mesh, TTF_QUALITY_NORMAL, TTF_FEATURES_DFLT);
        print_result_code(result);
        
        if (result == TTF_DONE && mesh) {
            printf("  Triangulation successful!\n");
            printf("  Vertices: %d, Faces: %d\n", mesh->nvert, mesh->nfaces);
            ttf_free_mesh(mesh);
        }
        
        ttf_free_svg_path(svg_path);
    }
}

int main(int argc, char* argv[]) {
    printf("========================================\n");
    printf("SVG Path Triangulation Test\n");
    printf("ttf2mesh Extended Functionality\n");
    printf("========================================\n");
    
    test_svg_path_string();
    test_svg_with_curves();
    test_svg_file();
    test_complex_svg_commands();
    
    printf("\n========================================\n");
    printf("All tests completed!\n");
    printf("========================================\n");
    
    return 0;
}
