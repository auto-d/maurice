import java.awt.*;
import java.awt.image.*;
import javax.swing.*;
import java.net.*;
import java.io.*;
import java.util.*;
import java.lang.*; 

public class Localization extends JPanel {
	
	//should really be called localizerState
	enum PDFState { SAMPLE_TAKEN, INITIAL, RESAMPLED, UPDATED, POSE };  
	public enum FeatureType { COLOR, AVG_COLOR, EDGE, BLEND }; 
	
	int active, mx_g, my_g, x1_g, y1_g, x2_g, y2_g, pix_g, conf_g;
	MemoryImageSource source;
	Image image;
	int width;
	int height;
	int pixels[];

	ServerSocket m_serverSocket;
	volatile Particle[] m_pdf;
	PDFState m_pdfState;
	static FeatureType m_feature;
	
	// pose estimate, should be a struct that's reused by Particle
	float m_x;
	float m_y; 
	float m_confidence; 

	Color m_iniColor; 
	Color m_resColor; 
	Color m_updColor;   
	
	volatile Particle[] m_particles;
	
	public static boolean m_overlayMatches = true;
	
	Localization() {
		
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

		m_iniColor = Color.gray; 
		m_resColor = Color.red; 
		m_updColor = Color.blue;
		
		m_pdf = new Particle[0];
		m_pdfState = PDFState.INITIAL;
		m_feature = FeatureType.BLEND; 
		
		m_particles = new Particle[624];
		for (int i = 0; i < 624; i++) { m_particles[i] = new Particle(); }
	}
    
	public void listen() {
		
		/*
		 * start a thread to listen and update the pdf-
		 */

		active = 1;
	
		try {

			m_serverSocket = new ServerSocket(6400);
			
			Socket clientSocket = null;
			
			System.out.println("Listening for PDF data on port 6400...");
			clientSocket = m_serverSocket.accept();					

			BufferedReader in = new BufferedReader(new InputStreamReader(
					clientSocket.getInputStream()));

			String inputLine;

			// Scanner s = new Scanner(clientSocket.getInputStream());
			
			int index = 0;  	
			int[] r = new int[28];
			int[] g = new int[28];
			int[] b = new int[28];
			int[] r2 = new int[28];
			int[] g2 = new int[28];
			int[] b2 = new int[28];	
			
			while ((active == 1) && (inputLine = in.readLine()) != null) {
				
				//System.out.println(inputLine);
				
				Particle p = new Particle();
				Scanner s = new Scanner(inputLine);
				
				try {
									
					if ((m_pdf.length == 0) && (null != s.findInLine("Initializing PDF with (\\d+) particles"))) {
						
						System.out.println("Allocating " + s.match().group(1) + " particles...");
						m_pdf = new Particle[Integer.parseInt(s.match().group(1))];
						
					} else if (null != s.findInLine("\\[\\*\\] Old population\\.\\.\\.")) {
						
						//System.out.println("INITIAL");
						
						m_pdfState = PDFState.INITIAL;
					} else if (null != s.findInLine("\\[\\*\\] Position estimate:")) {

						//103.11 x  79.29 y / 179 degrees (1.00)
						m_pdfState = PDFState.POSE;
	
						s.skip("\\s*");
						m_x = s.nextFloat();					

						s.skip("\\s*x\\s*");
						m_y = s.nextFloat();					

						s.skip("\\s*y /\\s*");
						s.nextInt();
						
						s.skip("\\s*degrees\\s*\\[\\s");
						m_confidence = s.nextFloat();
						
						System.out.println("Pose estimate: "+m_x+" "+m_y+" "+m_confidence);
						
						repaint(); 
						 
					} else if (null != s.findInLine("\\[\\*\\] Sampled feature\\.\\.\\.")) {
						
						//System.out.println("SAMPLE_TAKEN");
						
						m_pdfState = PDFState.SAMPLE_TAKEN; 	
						
						Histogram.readHistogram(in, r, g, b);
						Histogram.printHistogram(r, g, b);
						
						/*
						 * oops if it's the blended feature we need multiple histograms
						 */
						if (m_feature != FeatureType.BLEND) {
							
							Histogram.getBestMatches(r, g, b, m_particles);
							
						} else {
							
							Histogram.readHistogram(in, r2, g2, b2);
							Histogram.printHistogram(r2, g2, b2);
							Histogram.getBestMatches2(r, g, b, r2, g2, b2, m_particles);							
						}
						
					} else if (null != s.findInLine("\\[\\*\\] Resampling distribution\\.\\.\\.")) {
						
						//System.out.println("RESAMPLED");
						
						m_pdfState = PDFState.RESAMPLED; 
						
					} else if (null != s.findInLine("\\[\\*\\] Updated population\\.\\.\\.")) {
						
						//System.out.println("INITIAL (UPDATED)");
						
						//m_pdfState = PDFState.UPDATED;
						m_pdfState = PDFState.INITIAL; 
					} else if (null != s.findInLine("\\[\\*\\] Using feature type: COLOR")) {
						
						m_feature = FeatureType.COLOR;
						
					} else if (null != s.findInLine("\\[\\*\\] Using feature type: AVERAGED COLOR")) {
						
						m_feature = FeatureType.AVG_COLOR;
						
					} else if (null != s.findInLine("\\[\\*\\] Using feature type: EDGE")) {
						
						m_feature = FeatureType.EDGE;
						
					} else if (null != s.findInLine("\\[\\*\\] Using feature type: BLEND")) {
						
						m_feature = FeatureType.BLEND;

					} else {

						index = s.nextInt(); 

						s.skip("\\s*->\\s*");
						p.x = s.nextFloat();					

						s.skip("\\s*x\\s*");
						p.y = s.nextFloat();					

						s.skip("\\s*y /\\s*");
						p.theta = s.nextInt();

						s.skip("\\s*degrees \\(");
						p.weight = s.nextFloat();						

						if (index <= m_pdf.length) {

							m_pdf[index - 1] = p; 
						}

						if (index == m_pdf.length) {
							
							//System.out.println("Requesting repaint...");
							repaint();
						}
					}
				} catch (java.util.InputMismatchException e) {
					//System.err.println(e.toString() + "[" + inputLine + "]");
				} catch (java.util.NoSuchElementException e) {
					//System.err.println(e.toString() + "[" + inputLine + "]");
				}	
			}

			in.close();
			clientSocket.close();
			m_serverSocket.close();

		} catch (IOException e) {
			System.err.println(e.toString());
		}
		
		return;
	}

	public void stop() {
		
		/**oops doesn't work we stole the thread above :P */
		active = 0;
	}

	public void setColors(Color initial, Color resampled, Color updated) {
	
		m_iniColor = initial; 
		m_resColor = resampled; 
		m_updColor = updated; 
		
	}
	
	public void paintComponent(Graphics g) {
		
		int w, h;
		final int x_max = 205; //inches 
		final int y_max = 160; //inches

		w = getSize().width;
		h = getSize().height;
			
		if (m_pdfState == PDFState.INITIAL) {

			// tabula rasa
			g.setColor(Color.darkGray);
			g.fillRect(0, 0, w, h);
			
			// obstAcles
			g.setColor(Color.gray);
			
			// walls
			g.drawRect(0, 0, w - 1, h - 1);
			g.drawRect(1, 1, w - 2, h - 2);
			
			// desk
			g.fillRect((int)((6.0   / x_max) * (float)w), 
					   (int)((24.0  / y_max) * (float)h), 
					   (int)((28.0  / x_max) * (float)w), 
					   (int)((66.0  / y_max) * (float)h));

			// bookcase		
			int xpts[] = {10, 1, 26, 35 };
			int ypts[] = {y_max - 37, y_max - 26, y_max - 3, y_max - 13};
			
			for (int j = 0; j < 4; j++) {
				xpts[j] = (int)(((float)xpts[j] / x_max) * (float)w); 
				ypts[j] = (int)(((float)ypts[j] / y_max) * (float)h);
			}

			g.fillPolygon(xpts, ypts, 4);  
			
			// chair
			g.fillOval((int)((2.0   / x_max) * (float)w), 
					   (int)((94.0  / y_max) * (float)h), 
					   (int)((25.0  / x_max) * (float)w), 
					   (int)((25.0  / y_max) * (float)h));
			
			// file cabinet
			g.fillRect((int)((68.0  / x_max) * (float)w), 
					   (int)((136.5 / y_max) * (float)h), 
					   (int)((40.0  / x_max) * (float)w), 
    				   (int)((21.0  / y_max) * (float)h));
					   
			// wall 1
			g.fillRect((int)((124.0 / x_max) * (float)w), 
					   (int)((0.0   / y_max) * (float)h), 
					   (int)((7.0   / x_max) * (float)w), 
 				       (int)((43.0  / y_max) * (float)h));
			
			// wall 2
			g.fillRect((int)((124.0 / x_max) * (float)w), 
					   (int)((91.0  / y_max) * (float)h), 
					   (int)((7.0   / x_max) * (float)w), 
 				       (int)((69.0  / y_max) * (float)h));

			// stairs down
			g.fillRect((int)((124.0 / x_max) * (float)w), 
					   (int)((113.0 / y_max) * (float)h), 
					   (int)((34.0   / x_max) * (float)w), 
 				       (int)((47.0  / y_max) * (float)h));

			// stair post
			g.fillRect((int)((157.0 / x_max) * (float)w), 
					   (int)((109.0 / y_max) * (float)h), 
					   (int)((6.0   / x_max) * (float)w), 
 				       (int)((51.0  / y_max) * (float)h));
			
			// stairs up
			g.fillRect((int)((162.0 / x_max) * (float)w), 
					   (int)((119.0 / y_max) * (float)h), 
					   (int)((43.0   / x_max) * (float)w), 
 				       (int)((41.0  / y_max) * (float)h));
			
			// table legs
			g.fillRect((int)((190.0 / x_max) * (float)w), 
					   (int)((49.0  / y_max) * (float)h), 
					   (int)((2.0   / x_max) * (float)w), 
 				       (int)((2.0   / y_max) * (float)h));
			g.fillRect((int)((190.0 / x_max) * (float)w), 
					   (int)((92.0  / y_max) * (float)h), 
					   (int)((2.0   / x_max) * (float)w), 
				       (int)((2.0   / y_max) * (float)h));			
			g.fillRect((int)((202.0 / x_max) * (float)w), 
					   (int)((49.0  / y_max) * (float)h), 
					   (int)((2.0   / x_max) * (float)w), 
				       (int)((2.0   / y_max) * (float)h));
			g.fillRect((int)((202.0 / x_max) * (float)w), 
					   (int)((92.0  / y_max) * (float)h), 
					   (int)((2.0   / x_max) * (float)w), 
				       (int)((2.0   / y_max) * (float)h));			
				
			int x, y, diameter; 

			if (m_overlayMatches) {
				
				g.setColor(Color.GREEN);

				//
				// render all matches, with diameter representing the quality of 
				// each match
				//
				// render orientation indicator
				//                     0  45  90 135 180 225 270 315
				final int tXmap[] = {  0,  10,  10,  10,  0, -10, -10, -10 };
				final int tYmap[] = { -10, -10,  0,  10,  10,  10,  0, -10 };

				for (int i = 0; i < 624; i++) {

					x = (int)((m_particles[i].x / x_max) * (float)w); 
					y = (int)((m_particles[i].y / y_max) * (float)h);

					diameter = (int) (m_particles[i].weight * 10) ;	

					int ix = m_particles[i].theta / 45;
					if (ix >= 8) { ix = 0; }
					g.drawOval(x - diameter/2 + tXmap[ix], y - diameter/2 + tYmap[ix], diameter, diameter);
				}
			}

			g.setColor(m_iniColor);
	
		} else if (m_pdfState == PDFState.RESAMPLED) {
			g.setColor(m_resColor);
		} else {
			g.setColor(m_updColor); 
		}
		// i can has cheeseburger?
		if ((active == 1) && (m_pdfState != PDFState.SAMPLE_TAKEN)) {
			
			int x, y, diameter; 						
		
			if (m_pdfState != PDFState.POSE) {
				
				// print particle population (aka PDF representation)  
				for (int i = 0; i < m_pdf.length; i++) {

					// scale particle to window.  convenient that maurice's coordinate 
					// system and the AWTs have the origin (0,0) at upper left so no 
					// translation req'd
					x = (int)((m_pdf[i].x / x_max) * (float)w); 
					y = (int)((m_pdf[i].y / y_max) * (float)h);
					//System.out.println(i + "::" + x + "," + y + " ::" + m_pdf[i].toString());

					// render particle
					diameter = (int)(2 * m_pdf[i].weight * m_pdf.length); 
					if (diameter > 0) { diameter+=2; }

					//g.fillOval(Math.max(x - diameter/2, 3), Math.max(y - diameter/2, 3), diameter, diameter);
					g.fillOval(x - diameter/2, y - diameter/2, diameter, diameter);
					//System.out.println(" ==>" + m_pdf[i].weight + " -- " + diameter);

					// render orientation indicator
					//                     0  45  90 135 180 225 270 315
					final int tXmap[] = {  0,  1,  1,  1,  0, -1, -1, -1 };
					final int tYmap[] = { -1, -1,  0,  1,  1,  1,  0, -1 };

					int ix = m_pdf[i].theta / 45;
					if (ix >= 8) { ix = 0; }
					Color c = g.getColor();
					g.setColor(Color.black);
					g.fillRect(x, y, 1, 1);
					g.fillRect(x + tXmap[ix], y + tYmap[ix], 1, 1);
					g.setColor(c);
				}
			}
			// print pose estimate & confidence
			x = (int)((m_x / x_max) * (float)w); 
			y = (int)((m_y / y_max) * (float)h);
	 
			diameter = (int)((1.0f - m_confidence) * (float)w);
			
			Color c = g.getColor(); 
			g.setColor(Color.red);
				//alpha?
			g.drawOval(x - diameter/2, y-diameter/2, diameter, diameter);
			g.setColor(c);
		}
	}
}
