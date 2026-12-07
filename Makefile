
CXX      = g++
CXXFLAGS = -std=c++11 -Wall

# 1. TELL COMPILER WHERE TO FIND HEADERS
#    -Iinclude tells it to look in your new 'include' folder
#    We also keep the system paths for Windows/Mac libraries
PROJECT_INCLUDES = -Iinclude

# Detect OS
UNAME_S := $(shell uname -s)

# --- MAC OS ---
ifeq ($(UNAME_S), Darwin)
    SYS_INCLUDES = -I/opt/homebrew/include -I/usr/local/include
    LIBRARY_PATHS = -L/opt/homebrew/lib -L/usr/local/lib
    LDFLAGS = -lglfw -lglew -framework OpenGL
    CLEAN_CMD = rm -f

# --- WINDOWS ---
else
    # Update these paths for your Windows machine!
    SYS_INCLUDES = -I"C:\Libraries\glfw\include" -I"C:\Libraries\glew\include"
    LIBRARY_PATHS = -L"C:\Libraries\glfw\lib" -L"C:\Libraries\glew\lib"
    LDFLAGS = -lglfw3 -lglew32 -lopengl32 -lgdi32 -luser32 -lkernel32
    CLEAN_CMD = del
endif

# Combine Include Paths
ALL_INCLUDES = $(PROJECT_INCLUDES) $(SYS_INCLUDES)

# Output Name
TARGET = helloTriangle

# 2. TELL MAKE WHERE SOURCE CODE IS
SRC = helloTriangle.cpp

# --- BUILD TARGETS ---

all: $(TARGET)

$(TARGET): $(SRC)
	$(CXX) $(CXXFLAGS) $(ALL_INCLUDES) $(LIBRARY_PATHS) $(SRC) -o $(TARGET) $(LDFLAGS)

clean:
	$(CLEAN_CMD) $(TARGET)