CFLAGS = -std=c99 -O2 -Wall -Wextra
test: test-timer test-video
test-timer: build/test_timer
	./build/test_timer tests/cases/timer_V0.5.txt tests/cases/timer_V0.6.txt tests/cases/timer_V0.7.txt tests/cases/timer_V0.8.txt tests/cases/timer_V0.9.txt tests/cases/timer_V0.10.txt
test-video: build/test_video
	./build/test_video tests/data
build/%: tests/%.c src/gime.c src/gime_video.c src/gime.h
	@mkdir -p build
	$(CC) $(CFLAGS) -o $@ $< src/gime.c src/gime_video.c
clean:
	rm -rf build
