SRC = ../tapdeck
OBJS = host_main.o gfx.o fonts_data.o ui.o text.o sharelink.o ndef.o topology.o track.o songs.o art.o arturl.o covers.o spare.o zapmsg.o tjpgd.o
JPEG = -DJD_FASTDECODE=2
CXXFLAGS = -std=c++17 -O2 -Wall -Wextra -Wno-unused-parameter $(JPEG)
host: $(OBJS)
	$(CXX) -o $@ $(OBJS)
host_main.o: host_main.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@
%.o: $(SRC)/%.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@
tjpgd.o: $(SRC)/tjpgd.c
	$(CC) -O2 $(JPEG) -c $< -o $@
clean:
	rm -f *.o host
