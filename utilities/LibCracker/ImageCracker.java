import java.awt.*;
import java.awt.image.*;
import java.awt.event.*;
import java.io.*;
import java.util.*;
import javax.imageio.*;
import javax.imageio.stream.*;
import javax.imageio.ImageWriteParam;

public class ImageCracker {

    BufferedImage image;

    public boolean writeImage(String name) {

        boolean ret = false;
        ImageWriter w = null;
        BufferedImage blah = null;

        try {

            Iterator writers = ImageIO.getImageWritersBySuffix("jpg");
            if (!(writers.hasNext())) {
                System.out.println("No readers for extension jpg");
                return false;
            }
            w = (ImageWriter) (writers.next());
            if (w == null) {
                System.out.println("No writers for extension jpg");
                return false;
            }

            File fo = new File(name);
            ImageOutputStream ios = ImageIO.createImageOutputStream(fo);
            w.setOutput(ios);
 
            ImageWriteParam iwparam = w.getDefaultWriteParam();
            iwparam.setCompressionMode(ImageWriteParam.MODE_EXPLICIT) ;
            iwparam.setCompressionQuality(1.0F);

            w.write(null, new IIOImage(image, null, null), iwparam);
            System.out.println(" File " + name + " written");

            ret = true;

            ios.close();

        } catch (Exception e) {

            System.out.println(e);
        }

        return ret;
    }

    public boolean loadImage(String name) {

        boolean ret = false;
        double INCHES_PER_MM = 0.0393700787;

        /*
         * Read the custom format from the image library... looks like so
         * 
         * | byte | byte | byte | byte |
         * | ------------------------- |
         * | version     | pad         |
         * | x loc       | y loc       |
         * | angle       | pad         |
         * | x pixels    | y pixels    |
         * |   r  |   g  |   b  |  r   |
         * |   g  |   b  |   r  |  g   |
         * |   b  |  .... 
         */

        try {

            FileInputStream fi = new FileInputStream(name);

            int pix, x, y, val, xDim, yDim;
            int red, green, blue;
            
            System.out.println(" Header contents:"); 

            val = fi.read(); 
            val |= (int)fi.read() << 8; 
            System.out.println("  Version: " + val); 
            fi.read(); fi.read(); 

            val = fi.read(); 
            val |= (int)fi.read() << 8; 
            System.out.println("  X displacement: " + val + "mm / " + val * INCHES_PER_MM + "\""); 

            val = fi.read(); 
            val |= (int)fi.read() << 8; 
            System.out.println("  Y displacement: " + val + "mm / " + val * INCHES_PER_MM + "\""); 

            val = fi.read(); 
            val |= (int)fi.read() << 8; 
            System.out.println("  Theta: " + val + " ticks / " + val / 10 + " degrees"); 
            fi.read(); fi.read(); 

            xDim = fi.read(); 
            xDim |= (int)fi.read() << 8; 
            System.out.println("  X pixels: " + xDim); 

            yDim = fi.read(); 
            yDim |= (int)fi.read() << 8; 
            System.out.println("  Y pixels: " + yDim); 
            System.out.println(); 

            if ((xDim > 0) && (yDim > 0)) {

                int pixels[] = new int[xDim * 2 * yDim];
                
                for (x = 0; x < xDim * 2 * yDim; x++) 
                    pixels[x] = 0;
                
                for (y = 0; y < yDim; y++) {			
                    
                    for (x = 0; x < xDim; x++) {
                        
                        red   = fi.read();
                        green = fi.read();
                        blue  = fi.read();
                    
                        pix = 0;
                        pix += blue;
                        pix += green << 8;
                        pix += red << 16;
                        Color pixColor = new Color(pix);

                        pixels[y * xDim * 2 + 2 * x]     = pixColor.getRGB();
                        pixels[y * xDim * 2 + 2 * x + 1] = pixColor.getRGB();
                    }
                }

                image = new BufferedImage(xDim * 2, yDim, BufferedImage.TYPE_INT_RGB);
                image.setRGB(0, 0, xDim * 2, yDim, pixels, 0, xDim * 2);
                
                ret = true; 

            }
            else { System.out.println(" File contains no image data"); }            
            
        } catch (Exception e) {
            
            System.out.println(e);
        }

        return ret; 
    }

    public boolean crackImage(String input, String output) {
        boolean ret = false;

        System.out.println("Unpacking " + input + "...");  
        if (loadImage(input)) { 

            writeImage(output); 
        }

        return ret; 
    }
}
