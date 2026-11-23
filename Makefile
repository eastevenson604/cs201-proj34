CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -g
TARGET = hospital
SRC = hospital.cpp

all: $(TARGET)

$(TARGET): $(SRC) BTree.h Hospital_Types.h CSVLoader.h Simulation.h
	$(CXX) $(CXXFLAGS) $(SRC) -o $(TARGET)

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET) $(TARGET).exe