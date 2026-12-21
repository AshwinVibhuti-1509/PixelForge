#ifndef PIXELFORGE_PIXEL_HPP
#define PIXELFORGE_PIXEL_HPP

class Pixel {
public:
    Pixel();
    Pixel(int red, int green, int blue);

    int getRed() const;
    int getGreen() const;
    int getBlue() const;

    void setRed(int red);
    void setGreen(int green);
    void setBlue(int blue);

private:
    unsigned char red;
    unsigned char green;
    unsigned char blue;
};

#endif
