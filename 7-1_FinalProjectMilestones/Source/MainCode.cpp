//////////////////////////////////////////////////////////////////////////////
// maincode.cpp
// ============
// gets called when application is launched - initializes GLEW, GLFW
//
//  AUTHOR: Brian Battersby - SNHU Instructor / Computer Science
//  Created for CS-330-Computational Graphics and Visualization, Nov. 1st, 2023
///////////////////////////////////////////////////////////////////////////////

#include <iostream>         // error handling and output
#include <cstdlib>          // EXIT_FAILURE

#include <GL/glew.h>        // GLEW library
#include <GLFW/glfw3.h>     // GLFW library

// GLM Math Header inclusions
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/glm.hpp>
#include <glm/gtx/transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "SceneManager.h"
#include "ViewManager.h"
#include "ShapeMeshes.h"
#include "ShaderManager.h"

/**
 * VM-aware mouse input configuration
 * -------------------------------------------------
 * Purpose:
 *   Detect Codio/Apporto-style Windows Server VMs and switch GLFW mouse mode
 *   to a VM-safe configuration that avoids runaway/spiral motion. On local PCs,
 *   enables the native ?disabled cursor? mode (and raw mouse if available).
 *
 * Scope:
 *   - Windows-only detector using registry EditionID.
 *   - No changes to ViewManager/camera.h are required.
 *
 * How it works:
 *   - IsWindowsServerEdition(): reads HKLM\...\CurrentVersion\EditionID and
 *     returns true if it contains ?Server? or ?Datacenter?.
 *   - ConfigureMouseForEnvironment():
 *       ? VM (EditionID = Server/Datacenter): GLFW_CURSOR_NORMAL
 *         Rationale: Hypervisors often report poor/warped deltas when
 *         cursor is disabled, causing spirals.
 *       ? Native (non-Server): GLFW_CURSOR_DISABLED + RAW_MOUSE_MOTION (if supported)
 *         Rationale: Best fidelity for physical mice on local PCs.
 *
 * Failure modes:
 *   - If the registry read fails, detector returns false and the app uses native mode.
 *   - If RAW_MOUSE_MOTION is unavailable, the native path still works with disabled cursor.
 *
 * Logging:
 *   - Prints a single-line summary of the chosen mode to stdout.
 */

 // Headers for the IsWindowsServerEdition function
#ifdef _WIN32
#include <windows.h>
#include <winreg.h>
#endif

// Returns true if the OS EditionID contains "Server" or "Datacenter"
// Used to detect VM environments on Windows (e.g., Codio and Apporto)
static bool IsWindowsServerEdition() {
#ifdef _WIN32
    HKEY h;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE,
        "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",
        0, KEY_READ | KEY_WOW64_64KEY, &h) != ERROR_SUCCESS) return false;
    char buf[256] = { 0 }; DWORD type = 0, sz = sizeof(buf);
    bool isServer = false;
    if (RegQueryValueExA(h, "EditionID", nullptr, &type, (LPBYTE)buf, &sz) == ERROR_SUCCESS && type == REG_SZ) {
        const std::string ed(buf);
        isServer = ed.find("Server") != std::string::npos || ed.find("Datacenter") != std::string::npos;
    }
    RegCloseKey(h);
    return isServer;
#else
    return false;
#endif
}

// Apply mouse mode for VM vs native
static void ConfigureMouseForEnvironment(GLFWwindow* w) {
    const bool isVm = IsWindowsServerEdition();

    if (isVm) {
        // VM: visible cursor; avoids spirals on many hypervisors
        glfwSetInputMode(w, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
        std::cout << "[Input] Environment=VM (Windows Server/Datacenter) | cursor=NORMAL\n";
    }
    else {
        // Native: disabled cursor + raw mouse if available
        glfwSetInputMode(w, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
#if GLFW_RAW_MOUSE_MOTION_SUPPORTED
        if (glfwRawMouseMotionSupported())
            glfwSetInputMode(w, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
#endif
        std::cout << "[Input] Environment=native | cursor=DISABLED"
#if GLFW_RAW_MOUSE_MOTION_SUPPORTED
            << " + raw"
#endif
            << "\n";
    }
}

//----------------- END VM-AWARE MOUSE CONFIGURATION -----------------//

// Namespace for declaring global variables
namespace
{
    // Macro for window title
    const char* const WINDOW_TITLE = "7-1 FinalProject and Milestones";

    // Main GLFW window
    GLFWwindow* g_Window = nullptr;

    // scene manager object for managing the 3D scene prepare and render
    SceneManager* g_SceneManager = nullptr;
    // shader manager object for dynamic interaction with the shader code
    ShaderManager* g_ShaderManager = nullptr;
    // view manager object for managing the 3D view setup and projection to 2D
    ViewManager* g_ViewManager = nullptr;
}

// Proper forward declarations
bool InitializeGLFW();
bool InitializeGLEW();

/***********************************************************
 *  main(int, char* )
 ***********************************************************/
int main(int argc, char* argv[])
{
    // if GLFW fails initialization, then terminate the application
    if (InitializeGLFW() == false)
    {
        return EXIT_FAILURE;
    }

    // try to create a new shader manager object
    g_ShaderManager = new ShaderManager();
    // try to create a new view manager object
    g_ViewManager = new ViewManager(g_ShaderManager);

    // try to create the main display window (makes context current)
    g_Window = g_ViewManager->CreateDisplayWindow(WINDOW_TITLE);

    ConfigureMouseForEnvironment(g_Window);

    // if GLEW fails initialization, then terminate the application
    if (InitializeGLEW() == false)
    {
        return EXIT_FAILURE;
    }

    // load the shader code from the external GLSL files
    g_ShaderManager->LoadShaders(
        "shaders/vertexShader.glsl",
        "shaders/fragmentShader.glsl");
    g_ShaderManager->use();

    // try to create a new scene manager object and prepare the 3D scene
    g_SceneManager = new SceneManager(g_ShaderManager);
    g_SceneManager->PrepareScene();

    // loop will keep running until the application is closed
    while (!glfwWindowShouldClose(g_Window))
    {
        // Enable z-depth
        glEnable(GL_DEPTH_TEST);

        // Clear the frame and z buffers
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // convert from 3D object space to 2D view
        g_ViewManager->PrepareSceneView();

        // refresh the 3D scene
        g_SceneManager->RenderScene();

        // Swap buffers
        glfwSwapBuffers(g_Window);

        // query the latest GLFW events
        glfwPollEvents();
    }

    // clear the allocated manager objects from memory
    if (g_SceneManager) { delete g_SceneManager;   g_SceneManager = nullptr; }
    if (g_ViewManager) { delete g_ViewManager;    g_ViewManager = nullptr; }
    if (g_ShaderManager) { delete g_ShaderManager;  g_ShaderManager = nullptr; }

    // Terminates the program successfully
    exit(EXIT_SUCCESS);
}

/***********************************************************
 *  InitializeGLFW()
 ***********************************************************/
bool InitializeGLFW()
{
    // GLFW: initialize and configure library
    glfwInit();

#ifdef __APPLE__
    // set the version of OpenGL and profile to use
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#else
    // set the version of OpenGL and profile to use
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#endif

    return true;
}

/***********************************************************
 *  InitializeGLEW()
 ***********************************************************/
bool InitializeGLEW()
{
    // GLEW: initialize
    GLenum GLEWInitResult = GLEW_OK;

    // for core profile contexts, required on many drivers
    glewExperimental = GL_TRUE;

    // try to initialize the GLEW library
    GLEWInitResult = glewInit();
    if (GLEW_OK != GLEWInitResult)
    {
        std::cerr << glewGetErrorString(GLEWInitResult) << std::endl;
        return false;
    }

    // Displays a successful OpenGL initialization message
    std::cout << "INFO: OpenGL Successfully Initialized\n";
    std::cout << "INFO: OpenGL Version: " << glGetString(GL_VERSION) << "\n" << std::endl;

    return true;
}
