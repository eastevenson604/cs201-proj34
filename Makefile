CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -g
TARGET = hospital
SRC = hospital.cpp
HEADERS = BTree.h Hospital_Types.h CSVLoader.h Simulation.h WaitEstimator.h SFMLCompat.h

# ---- SFML GUI ----
# Builds with SFML 2.6 or SFML 3.x (see SFMLCompat.h). Point SFML_DIR at your
# install if it isn't on the default search path, and use the compiler that
# SFML build was made with (Windows: SFML 2.6 -> GCC 13.1, SFML 3.1 -> GCC 14.2).
#   SFML 2.6:  mingw32-make gui SFML_DIR=C:/SFML-2.6.2
#   SFML 3.x:  mingw32-make gui SFML_DIR=C:/SFML-3.1.0 GUI_TARGET=build-sfml3/hospital_gui
# Keep the two builds in separate folders: each needs its own runtime DLLs
# next to the exe, and some of those DLLs share file names.
GUI_TARGET = hospital_gui
GUI_SRC = HospitalGUI.cpp
SFML_LIBS = -lsfml-graphics -lsfml-window -lsfml-system
ifdef SFML_DIR
SFML_INC = -I$(SFML_DIR)/include
SFML_LIBDIR = -L$(SFML_DIR)/lib
endif

all: $(TARGET)

$(TARGET): $(SRC) $(HEADERS)
	$(CXX) $(CXXFLAGS) $(SRC) -o $(TARGET)

run: $(TARGET)
	./$(TARGET)

gui: $(GUI_TARGET)

$(GUI_TARGET): $(GUI_SRC) $(HEADERS)
	$(CXX) $(CXXFLAGS) $(SFML_INC) $(GUI_SRC) -o $(GUI_TARGET) $(SFML_LIBDIR) $(SFML_LIBS)

run-gui: $(GUI_TARGET)
	./$(GUI_TARGET)

clean:
	rm -f $(TARGET) $(TARGET).exe $(GUI_TARGET) $(GUI_TARGET).exe

.PHONY: all run gui run-gui clean
