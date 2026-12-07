Assignment 3 — OpenGL Linear Transformations

A C++ / OpenGL application that demonstrates linear transformations,
MVP matrix pipelines, CPU vs GPU rendering performance, and multi-object
scenes with connecting-axis rotation animation.


FEATURES
--------
- OBJ file loading with separate triangle data structure
- Per-vertex color support via VBO/VAO
- External GLSL shader files (vertex + fragment)
- Interactive MVP matrix controls (translate, rotate, scale)
- CPU vs GPU transform comparison with live performance metrics
- Two-object scene with connecting-axis rotation animation (Rodrigues formula)


PROJECT STRUCTURE
-----------------
Assignment 3/
    helloTriangle.cpp       Main application
    Makefile
    assets/
        *.obj
    shaders/
        vertexGPU.glsl      GPU path: applies MVP in shader
        vertexCPU.glsl      CPU path: passes pre-transformed verts
        fragment.glsl       Outputs interpolated vertex color + tint


DEPENDENCIES
------------
- OpenGL 3.3+
- GLFW  — window and input
- GLEW  — OpenGL extension loading
- GLM   — math library (matrix/vector operations)

Install on macOS via Homebrew:
    brew install glfw glew glm


BUILD AND RUN
-------------
    make
    ./helloTriangle

To clean build artifacts:
    make clean


CONTROLS
--------
Arrow keys    Translate object X/Y
W / S         Translate object Z (zoom)
A / D         Rotate around Y axis
Q / E         Rotate around X axis
Z / X         Scale up / down
R             Toggle auto-rotate
T             Toggle GPU / CPU transform mode
O             Toggle connecting-axis orbit animation
ESC           Quit


CPU VS GPU PERFORMANCE
----------------------
The app benchmarks two approaches to applying the MVP matrix.

GPU path: uploads 64 bytes (one matrix uniform) per frame,
transform applied in parallel across all vertices in the vertex shader.

CPU path: transforms every vertex in a serial O(n) loop,
then re-uploads the full vertex buffer each frame.

Results on the F-16 mesh (13,620 vertices, VSync off):

    [GPU] avg=0.320 ms   fps=3122
    [CPU] avg=3.279 ms   fps=304
    CPU is 9.36x slower than GPU


TWO-OBJECT SCENE
----------------
Pressing O animates both objects rotating around the axis connecting
their centers using the Rodrigues rotation matrix for arbitrary axes:

    R(angle, k) = I*cos(a) + sin(a)*[k]x + (1-cos(a))*(k outer k)

Each object has its own independent VAO and VBO. During rendering:
    1. Bind VAO 1 -> send model matrix 1 -> draw
    2. Bind VAO 2 -> send model matrix 2 -> draw


NOTES
-----
- VSync is disabled (glfwSwapInterval(0)) for accurate benchmarking
- OBJ quad faces are automatically split into two triangles using
  fan triangulation to prevent missing faces
- Camera is fixed at (0, 0, 6) to frame all three objects in view
