import java.awt.*;
import java.awt.image.*;
import javax.swing.*;
import java.io.*;
import java.util.Scanner;

public class Histogram extends JPanel /* implements Serializable */{
	int active, mx_g, my_g, x1_g, y1_g, x2_g, y2_g, pix_g, conf_g;
	MemoryImageSource source;
	Image image;
	int width;
	int height;
	int pixels[];

	static int red1[] = new int[28];
	static 	int green1[] = new int[28];
	static int blue1[] = new int[28];
	static int gray1[] = new int[28];

	static int red2[] = new int[28];
	static int green2[] = new int[28];
	static int blue2[] = new int[28];
	static int gray2[] = new int[28];
	
	static Particle[] plib = new Particle[624];
	static int rlib[][] = new int[624][28];
	static int glib[][] = new int[624][28];
	static int blib[][] = new int[624][28];
	static int rlibS[][] = new int[624][28];
	static int glibS[][] = new int[624][28];
	static int blibS[][] = new int[624][28];
	static int rlibE[][] = new int[624][28];
	static int glibE[][] = new int[624][28];
	static int blibE[][] = new int[624][28];

	Histogram() {
		active = 0;
		setCursor(Cursor.getPredefinedCursor(Cursor.CROSSHAIR_CURSOR));
		// enableEvents(AWTEvent.MOUSE_EVENT_MASK |
		// AWTEvent.MOUSE_MOTION_EVENT_MASK);
		width = getSize().width;
		height = getSize().height;
		pixels = new int[width * height];
		source = new MemoryImageSource(width, height, pixels, 0, width);
		source.setAnimated(true);
		image = createImage(source);

		for (int i = 0; i < 624; i++) { 
			
			plib[i] = new Particle();
			
			/*
			 * flag these as empty.  this is downright silly. 
			 */
			rlib[0][0] = -1;
			rlibS[0][0] = -1;
			rlibE[0][0] = -1;
		}
	
	}
	
	public static void loadLibrary(String dir, int[][]r, int[][]g, int[][]b) {
		
		try {
	
			/*
			 * only load the image lib if it's not been populated once, utter
			 * hackery
			 */	
			if (-1 == r[0][0]) {
				
				ByteArrayInputStream is;

				System.out.println("Pre-loading image library...");
				for (int i = 1; i <= 624; i++) {

					System.out.print(".");
					if (0 == (i%80)) { System.out.println(); }

					is = loadImage(dir + i + ".img", false, plib[i-1]);
					byte image[] = new byte[is.available()];

					is.read(image);
					makeHistogram(image, r[i-1], g[i-1], b[i-1]);
				}			
				System.out.println();
			}
		}
		catch (IOException e) {
			System.out.println(e.getMessage());
		}
	}
	/*
	 * public void processEvent(AWTEvent e) {
	 * 
	 * repaint();
	 * 
	 * int button=((MouseEvent)e).getButton(); if(
	 * e.getID()==MouseEvent.MOUSE_PRESSED && button==1) {
	 *  }
	 *  }
	 */
	
	public static void readHistogram(BufferedReader in, int[] r, int[] g, int[] b) throws IOException {		
		
		Scanner s = new Scanner(in.readLine());
		s.skip("\\s*R:\\s*");
		for (int i = 0; i < 28; i++) { r[i] = s.nextInt(); }
		
		s = new Scanner(in.readLine());
		s.skip("\\s*G:\\s*");
		for (int i = 0; i < 28; i++) { g[i] = s.nextInt(); }
		
		s = new Scanner(in.readLine());
		s.skip("\\s*B:\\s*");
		for (int i = 0; i < 28; i++) { b[i] = s.nextInt(); }
	}
	
	public void getHistogram() {
		active = 1;
	  
		if (MainWindow.standalone) {
	        /* 
			 This is the proper implementation for this function, but I broke the histogram 
			 generation by fiddling with the width... no time to clean up atm... so copied 
			 the mess from a previous rev back in below.

			//
			// Make a histogram using the same algorit the camera does from the
			// currently loaded images in the camera jframe
			//			

			makeHistogram(CameraImage.pixels1, red1, green1, blue1);
			makeHistogram(CameraImage.pixels2, red2, green2, blue2);					

			System.out.print("**[1]***********************************************************************************\n"); 
			printHistogram(red1, green1, blue1);
			System.out.print("**[2]***********************************************************************************\n");
			printHistogram(red2, green2, blue2);			

			naiveCompare(red1, green1, blue1, red2, green2, blue2);
			*/

			
			//
			// Make a histogram using the same algorit the camera does from the currently
			// loaded image in the camera jframe 
			//			
	        int bin;
	        for (int i = 0; i < 28; i++) {
	        	red1[i] = 0; 
	        	green1[i] = 0; 
	        	blue1[i] = 0; 
	        	
	        	red2[i] = 0; 
	        	green2[i] = 0; 
	        	blue2[i] = 0;
	        }
	     
	        for (int y = 0; y < 143; y++) {
	        		
	        	for (int x = 0; x < 87; x++) {

	        		Color p1 = new Color(CameraImage.pixels1[y * CameraImage.width + 2 * x]);
	        		
	        		bin = (p1.getRed() - 16) / 8;
	        		bin = Math.min(Math.max(bin, 0),27);
	    	        red1[bin] += 2;
	    	        
	    	        bin = (p1.getGreen() - 16) / 8;
	    	        bin = Math.min(Math.max(bin, 0),27);
	    	        green1[bin] += 2;
	    	        
	    	        bin = (p1.getBlue() - 16) / 8;
	    	        bin = Math.min(Math.max(bin, 0),27);
	    	        blue1[bin] += 2;
	    	        
	        		Color p2 = new Color(CameraImage.pixels2[y * CameraImage.width + 2 * x]);
	        		
	        		bin = (p2.getRed() - 16) / 8;
	        		bin = Math.min(Math.max(bin, 0),27);
	    	        red2[bin] += 2;
	    	        
	    	        bin = (p2.getGreen() - 16) / 8;
	    	        bin = Math.min(Math.max(bin, 0),27);
	    	        green2[bin] += 2;
	    	        
	    	        bin = (p2.getBlue() - 16) / 8;
	    	        bin = Math.min(Math.max(bin, 0),27);
	    	        blue2[bin] += 2;	    	        
	        	}	
	        }				        
	        
	        System.out.print("**[1]***********************************************************************************\nR:");
	        for (int i = 0; i < 28; i++) {
	        	
	        	red1[i]   = (red1[i]   * 256) / (143 * 87 * 2);
	        	System.out.print("\t" + red1[i]);
	        }
	        
	        System.out.print("\nG:");
	        for (int i = 0; i < 28; i++) {

	        	green1[i] = (green1[i] * 256) / (143 * 87 * 2);
	        	System.out.print("\t" + green1[i]);
	        }
	        
	        System.out.print("\nB:"); 
	        for (int i = 0; i < 28; i++) {

	        	blue1[i]  = (blue1[i]  * 256) / (143 * 87 * 2);
	        	System.out.print("\t" + blue1[i]);
	        }
	        
	        System.out.print("\nMONO:");
	        for (int i = 0; i < 28; i++) {
	        	// note mono is the union, not just red 
	        	gray1[i] = (red1[i] + green1[i] + blue1[i]) / 3;
	        	System.out.print("\t" + gray1[i]);
	        }
	        
	        System.out.println(); 
	        
	        System.out.print("**[2]***********************************************************************************\nR:");
	        for (int i = 0; i < 28; i++) {
	        	
	        	red2[i]   = (red2[i]   * 256) / (143 * 87 * 2);
	        	System.out.print("\t" + red2[i]);
	        }
	        
	        System.out.print("\nG:");
	        for (int i = 0; i < 28; i++) {

	        	green2[i] = (green2[i] * 256) / (143 * 87 * 2);
	        	System.out.print("\t" + green2[i]);
	        }
	        
	        System.out.print("\nB:"); 
	        for (int i = 0; i < 28; i++) {

	        	blue2[i]  = (blue2[i]  * 256) / (143 * 87 * 2);
	        	System.out.print("\t" + blue2[i]);
	        }
	        
	        System.out.print("\nMONO:");
	        for (int i = 0; i < 28; i++) {
	        	// note mono is the union, not just red 
	        	gray2[i] = (red2[i] + green2[i] + blue2[i]) / 3;
	        	System.out.print("\t" + gray2[i]);
	        }
	        
	        System.out.println(); 
 
		    float q = edgeCompare(red1, green1, blue1, red2, green2, blue2);
		    
		    MainWindow.status_t.setText("Naive match quality: " + q); 
			
		} else if (MainWindow.mySerial.readHpacket() == 0) {
			System.out.println("Aborting H packet read...");
			MainWindow.commandVal = -1;
			active = 0;
		}
		
		repaint();
		return;
		
	}

	/*
	 * Fast and loose noise floor, determined from multiple pulls with lens
	 * cap on.
	 */
	final static int rFloor[] = { 0, 0, 0, 0, 5, 27, 58, 70, 53, 27, 8, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
	final static int gFloor[] = { 0, 0, 4, 18, 42, 60, 61, 41, 17, 6, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
	final static int bFloor[] = { 2, 0, 0, 0, 3, 17, 43, 68, 60, 36, 14, 5, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
	
	final static int rMax[] = { 0, 13, 66, 104, 86, 87, 78, 89, 73, 75, 77, 70, 64, 64, 56, 48, 45, 46, 50, 45, 34, 24, 17, 13, 13, 11, 10, 50 };
	final static int gMax[] = { 15, 58, 96, 85, 80, 85, 75, 83, 90, 85, 73, 58, 51, 29, 20, 13, 11, 11, 7, 7, 5, 7, 5, 3, 3, 3, 3, 19 };
	final static int bMax[] = { 43, 128, 129, 108, 93, 89, 73, 43, 22, 17, 13, 8, 6, 5, 5, 4, 3, 3, 3, 3, 3, 3, 3, 1, 1, 1, 0, 14};
	final static int normalizerMax = 3312; 
	
	// max - floor
	final static int rBase[] = { 0, 13, 66, 104, 81, 60, 20, 19, 20, 48, 69, 68, 64, 64, 56, 48, 45, 46, 50, 45, 34, 24, 17, 13, 13, 11, 10, 50 };
	final static int gBase[] = { 15, 58, 92, 67, 38, 25, 14, 42, 73, 79, 72, 58, 51, 29, 20, 13, 11, 11, 7, 7, 5, 7, 5, 3, 3, 3, 3, 19 };
	final static int bBase[] = { 41, 128, 129, 108, 90, 72, 30, -25, -38, -19, -1, 3, 5, 5, 5, 4, 3, 3, 3, 3, 3, 3, 3, 1, 1, 1, 0, 14 };
	final static int normalizerBase = 2563;

	static int normalizer = 0;
	
	public static float naiveCompare(int[] r1, int[] g1, int[] b1, int[] r2, int[] g2, int[] b2) {
		
		/*
		 * Build a value for normalizing the bin differencing that incorporates
		 * the noise floor. Since we've never seen a value higher than 128 or
		 * thereabouts out of the CMUCam use that as the max, instead of 256.
		 */
		final int HISTOGRAM_BINS = 28;

		if (normalizer == 0) {
			for (int i = 0; i < HISTOGRAM_BINS; i++) {
				normalizer += rFloor[i] + gFloor[i] + bFloor[i];
			}

			// normalizer = HISTOGRAM_BINS * 128 * 3 - normalizer;
			normalizer = HISTOGRAM_BINS * 32 * 3 - normalizer;
		}

		int d = 0;

		/*
		 * Difference the bins... and return the naive similarity measure
		 */
		for (int i = 0; i < HISTOGRAM_BINS; i++) {
			d += Math.abs(r1[i] - r2[i]);
			d += Math.abs(g1[i] - g2[i]);
			d += Math.abs(b1[i] - b2[i]);
		}

		return 1.0f - (float) d / normalizer;		
	}

	static int r[] = new int[28];
	static int g[] = new int[28];
	static int b[] = new int[28];		
	
	public static float naiveCompare2(int[] r1, int[] g1, int[] b1, int[] r2, int[] g2, int[] b2) {
		
		int d = 0;
		
		// compute differences in each bin
		for (int i = 0; i < 28; i++) {
			d = Math.abs(r1[i] - r2[i]) - rFloor[i];
			r[i] = (d < 0) ? 0 : d;
			d = Math.abs(g1[i] - g2[i]) - gFloor[i];
			g[i] = (d < 0) ? 0 : d;
			d = Math.abs(b1[i] - b2[i]) - bFloor[i];
			b[i] = (d < 0) ? 0 : d;
		}

		//@todo scale each bin according to max bin data
		
		// sum differences
		d = 0; 
		for (int i = 0; i < 28; i++) {
			
			d += r[i] + g[i] + b[i]; 
		}		
		
		// simple scaling down to 0-1.0 range to create a 'quality' measure
		float f = 1.0f - (float)d / (3 * 28 * 8);
		f *= f; 
		return (f < 0) ? 0 : f; 
	}
	
	public static float edgeCompare(int[] r1, int[] g1, int[] b1, int[] r2, int[] g2, int[] b2) {
		
		final int EDGE_THRESHOLD = 5;
		
		int s = 0; 
		int t = 0;
		
		// compute differences in each bin, while summing total count, omitting 
		// insignificant edges (via threshold)
		for (int i = EDGE_THRESHOLD; i < 28; i++) {
			r[i] = Math.abs(r1[i] - r2[i]);
			g[i] = Math.abs(g1[i] - g2[i]);
			b[i] = Math.abs(b1[i] - b2[i]);
			s += r[i] + g[i] + b[i]; 
			
			t += r1[i] + r2[i];
			t += g1[i] + g2[i];
			t += b1[i] + b2[i];  
		}

		// scale to 0-1.0 to create quality measure (used as match probability)
		float f = 1.0f - (float)s / (t / 2);
		f *= f; 
		return (f < 0) ? 0 : f; 
	}
	
	public static void makeHistogram(byte[] image, int[] r, int[]g, int[]b) {
		
		int[] image2 = new int[image.length / 3];

		for (int i = 0; i < image2.length; i++) { 
			
			int p = 0; 
			p = image[i * 3 + 2];
			p += image[i * 3+ 1] << 8; 
			p += image[i * 3] << 16; 

			image2[i] = p;
		}
		
		makeHistogram(image2, r, g, b);
	}
	
	public static void makeHistogram(int[] image, int[] r, int[]g, int[]b) {

		int bin;
	
		for (int i = 0; i < 28; i++) {			
			
			r[i] = 0;
			g[i] = 0;
			b[i] = 0;
		}

		if (image.length == 143 * 87) { 
					
			for (int y = 0; y < 143; y++) {

				for (int x = 0; x < 87; x++) {

					Color p = new Color(image[y * 87 + x]);

					bin = (p.getRed() - 16) / 8;
					if (bin > 27) {
						bin = 27;
					}
					if (bin >= 0) {
						r[bin] += 2;
					}

					bin = (p.getGreen() - 16) / 8;
					if (bin > 27) {
						bin = 27;
					}
					if (bin >= 0) {
						g[bin] += 2;
					}

					bin = (p.getBlue() - 16) / 8;
					if (bin > 27) {
						bin = 27;
					}
					if (bin >= 0) {
						b[bin] += 2;
					}
				}
			}
		
			for (int i = 0; i < 28; i++) { r[i] = (r[i] * 256) / (143 * 87 * 2); }
			for (int i = 0; i < 28; i++) { g[i] = (g[i] * 256) / (143 * 87 * 2); }
			for (int i = 0; i < 28; i++) { b[i] = (b[i] * 256) / (143 * 87 * 2); }
		}
		
		return;
	}
	public static void printHistogram(int[] r, int[]g, int[] b) {
		
		System.out.println();		
		System.out.print("R:");		
		for (int i = 0; i < 28; i++) { System.out.print("\t" + r[i]); }

		System.out.print("\nG:");
		for (int i = 0; i < 28; i++) { System.out.print("\t" + g[i]); }

		System.out.print("\nB:");
		for (int i = 0; i < 28; i++) { System.out.print("\t" + b[i]); }

		System.out.print("\nMONO:");
		for (int i = 0; i < 28; i++) { System.out.print("\t" + (r[i] + g[i] + b[i]) / 3); }

		System.out.println();
	}
	
	public static ByteArrayInputStream loadImage(String name, boolean printHeader, Particle p) 
	throws java.io.FileNotFoundException, java.io.IOException
	{

		FileInputStream fi = new FileInputStream(name);
			
		int size = fi.available();
		byte imageBytes[] = new byte[size];
		fi.read(imageBytes, 0, size);
		ByteArrayInputStream i = new ByteArrayInputStream(imageBytes);

		int v,x,y,t,w,h;

		v = i.read() | (i.read() << 8);
		i.read();
		i.read();
		x = i.read() | (i.read() << 8);
		y = i.read() | (i.read() << 8);
		t = i.read() | (i.read() << 8);
		i.read();
		i.read();
		w = i.read() | (i.read() << 8);
		h = i.read() | (i.read() << 8);
		
		p.x = (int) (x / 25.4); 
		p.y = (int) (y / 25.4); 
		p.theta = t / 10; 
		
		if (printHeader) {
			
			System.out.println("Version:        " + v);
			System.out.println("X displacement: " + (int) (x / 25.4) + "\"");		
			System.out.println("Y displacement: " + (int) (y / 25.4) + "\"");
			System.out.println("Theta:          " + t / 10 + " degrees");
			System.out.println("X pixels:       " + w);		
			System.out.println("Y pixels:       " + h);
		}
		
	 	return i;
	}

	public void compareAllImages() {

		JFileChooser open_d = new JFileChooser("p:\\Maurice\\data\\test");		
		open_d.setDialogTitle("Select image file to compare");
		int result = open_d.showOpenDialog(null);
	
		if (result == JFileChooser.APPROVE_OPTION) {
			
			File file = open_d.getSelectedFile();

			JFileChooser opend_d = new JFileChooser("C:\\Projects\\backup\\1August2007\\Maurice\\data");
			opend_d.setFileSelectionMode(JFileChooser.DIRECTORIES_ONLY);
			opend_d.setDialogTitle("Select image library to compare");
			result = opend_d.showOpenDialog(null);			
			
			if (result == JFileChooser.APPROVE_OPTION) {

				try {
					File library  = opend_d.getSelectedFile();
					String dir = library.toString();

					if (!dir.endsWith("/")) { dir += "/"; }

					Particle p = new Particle(); 
					System.out.println("--<"+file+">---------------------------------------------------------");
					ByteArrayInputStream is = loadImage(file.toString(), false, p);
					byte image[] = new byte[is.available()]; 
					int[] r1 = new int[28];
					int[] g1 = new int[28];
					int[] b1 = new int[28];
					int[] r2 = new int[28];
					int[] g2 = new int[28];
					int[] b2 = new int[28];

					is.read(image);
					makeHistogram(image, r1, g1, b1);
					printHistogram(r1, g1, b1); 
					
					int high = 0;
					int low = 0; 
					float best[] = new float[10];
					int ibest[] = new int[10];
					float worst[] = new float[10];
					int iworst[] = new int[10];
					for (int i = 0; i < 10; i++) { best[i] = 0; worst[i] = 1; }
					int j; 
					for (int i = 1; i <= 624; i++) {

						//System.out.println("--["+i+".img]---------------------------------------------------------");					

						is = loadImage(dir + i + ".img", false, p);
	
						is.read(image);
						makeHistogram(image, r2, g2, b2);
						//printHistogram(r2, g2, b2); 
						
						float q = edgeCompare(r1, g1, b1, r2, g2, b2);
						System.out.println(i + "\t" + q);
						
						high = 0;
						low = 0; 
						//
						// find the least deserving crap match, if q is crappier, swap it in
						// -otherwise-
						// find the least deserving good match, if q is better, swap it in
						//
						for (j = 0; j < 10; j++) {
							if (worst[j] > worst[high]) { high = j; }
						}
						if ((q != 0) && (q < worst[high])) { worst[high] = q; iworst[high] = i; }
							
						for (j = 0; j < 10; j++) {
							if (best[j] < best[low]) { low = j; }
						}
						if ((q != 1) && (q > best[low])) { best[low] = q; ibest[low] = i; }
					}
					
					System.out.println(" Best Matches   Worst Matches");
					System.out.println(" ----------------------------");
					for (j = 0; j < 10; j++) {
						
						System.out.println("    " + best[j] + "(" + ibest[j] + ")        " + worst[j] + "(" + iworst[j] + ")");
					}
				}
				catch (java.io.FileNotFoundException e) {
					System.out.println(e.getMessage());
				}
				catch (java.io.IOException e) {
					System.out.println(e.getMessage());
				}
			}
		}
	}

	// does essentially the same things as compareAll above, but returns results 
	// in an array.  should refactor compareAll, etc... but no time eh. 
	public static void getBestMatches(int[] r1, int[] g1, int[] b1, Particle[] p) {

		System.out.println("Comparing histogram to library...");
		for (int i = 0; i < 624; i++) {

			// use the weight to report quality
			p[i] = plib[i];
			
			if (Localization.FeatureType.COLOR == Localization.m_feature) {

				loadLibrary("C:\\Projects\\backup\\1August2007\\Maurice\\data\\image_library\\", rlib, glib, blib);				
				
				p[i].weight = naiveCompare2(r1, g1, b1, rlib[i], glib[i], blib[i]);
				
			} else if (Localization.FeatureType.AVG_COLOR == Localization.m_feature) {
			
				loadLibrary("C:\\Projects\\backup\\1August2007\\Maurice\\data\\smooth_library\\", rlibS, glibS, blibS);
				p[i].weight = naiveCompare2(r1, g1, b1, rlibS[i], glibS[i], blibS[i]);
				
			} else if (Localization.FeatureType.EDGE == Localization.m_feature) {
				
				loadLibrary("C:\\Projects\\backup\\1August2007\\Maurice\\data\\edge_library\\", rlibE, glibE, blibE);
				p[i].weight = edgeCompare(r1, g1, b1, rlibE[i], glibE[i], blibE[i]);
				
			} else {
				
				System.out.println("OOPS.  FEATURE NOT SUPPORTED EH");
			}
		}
		System.out.println("Done.");
	}
	
	public static void getBestMatches2(int[] r1, int[] g1, int[] b1, int[] r2, int[] g2, int[] b2, Particle[] p) {

		System.out.println("Comparing histogram to library...");
		for (int i = 0; i < 624; i++) {

			// use the weight to report quality
			p[i] = plib[i];
			
			if (Localization.FeatureType.BLEND == Localization.m_feature) {

				loadLibrary("C:\\Projects\\backup\\1August2007\\Maurice\\data\\smooth_library\\", rlibS, glibS, blibS);
				loadLibrary("C:\\Projects\\backup\\1August2007\\Maurice\\data\\edge_library\\", rlibE, glibE, blibE);
				
				p[i].weight = 
					naiveCompare2(r1, g1, b1, rlibS[i], glibS[i], blibS[i]) *
					edgeCompare(r2, g2, b2, rlibE[i], glibE[i], blibE[i]);
			} else {
			 
				System.out.println("OOPS.  FEATURE TYPE NOT SUPPORTED.");
			}
		}
		System.out.println("Done.");
	}

	public void stop() {
		active = 0;
	}

	public void paintComponent(Graphics g) {

		int w_width, w_height, ox, oy;

		w_width = getSize().width;
		w_height = getSize().height;
		ox = (w_width - 320) / 2;
		oy = (w_height - 320) / 2;
		// g.setColor(Color.white);
		g.setColor(Color.darkGray);
		g.fillRect(0, 0, w_width, w_height);
		g.setColor(Color.green);
		g.drawRect(ox, oy, 320, 320);

		// Motion Middle Mass
		if (active == 1) {
			if (MainWindow.channel_c.getSelectedIndex() == 0)
				g.setColor(Color.red);
			else if (MainWindow.channel_c.getSelectedIndex() == 1)
				g.setColor(Color.green);
			else
				g.setColor(Color.blue);

			for (int x = 0; x < 28; x++) {
				int pt;
				if (MainWindow.standalone) {
					if (g.getColor() == Color.red) {
						pt = red1[x];
					} else if (g.getColor() == Color.green) {
						pt = green1[x];
					} else {
						pt = blue1[x];
					}
				} else {
					pt = MainWindow.mySerial.histogram[x];
				}
				if (pt > 160)
					pt = 160;
				g.fillRect(x * 10 + ox + 15, oy + 2 * (160 - pt), 10,
						320 - (2 * (160 - pt)));

			}
		}

	}

}
