#include "Pixel.hpp"

#include <algorithm>

namespace {
unsigned char channelByte(int value) {
    return static_cast<unsigned char>(std::clamp(value, 0, 255));
}
} // namespace

Pixel::Pixel() : red(0), green(0), blue(0) {}

Pixel::Pixel(int red, int green, int blue)
    : red(channelByte(red)), green(channelByte(green)), blue(channelByte(blue)) {}

int Pixel::getRed() const { return red; }

int Pixel::getGreen() const { return green; }

int Pixel::getBlue() const { return blue; }

void Pixel::setRed(int value) { red = channelByte(value); }

void Pixel::setGreen(int value) { green = channelByte(value); }

void Pixel::setBlue(int value) { blue = channelByte(value); }
