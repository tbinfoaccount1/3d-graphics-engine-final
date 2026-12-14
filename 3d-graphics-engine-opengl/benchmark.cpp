#include <SDL3/SDL.h>
#include <iostream>
#include "benchmark.h"
#include <string>

Benchmark::Benchmark() {};

std::string formatTime(Uint64 ns)
{
	int ms = (ns / 1000000) % 1000;
	int s = (ns / 1000000000) % 60;
	int min = (ns / 60000000000) % 60;
	return std::to_string(min) + ":" + std::to_string(s) + "." + std::to_string(ms);
}

void Benchmark::startMeasure()
{
	totalFrames = 0;
	startTime = SDL_GetTicksNS();
	measuring = true;
}

void Benchmark::pauseMeasure()
{
	pauseStartTime = SDL_GetTicksNS();
	measuring = false;
}

void Benchmark::resumeMeasure()
{
	Uint64 pausedTime = SDL_GetTicksNS() - pauseStartTime;
	totalPausedTime += pausedTime;
	measuring = true;
}

void Benchmark::stopMeasure()
{
	Uint64 deltaTime = SDL_GetTicksNS() - startTime - totalPausedTime;

	Uint64 timePerFrame = deltaTime / totalFrames;

	float fps = (1000000000.0f / timePerFrame);

	std::cout << "\n***** BENCHMARK *****\n  FPS: " << fps << "\n  Loading Time: " << formatTime(loadingTime) << "\n*********************\n\n";
}

void Benchmark::handleFrame()
{
	totalFrames++;
}

void Benchmark::startLoading()
{
	loadingTime = SDL_GetTicksNS();
}

void Benchmark::stopLoading()
{
	loadingTime = SDL_GetTicksNS() - loadingTime;
}