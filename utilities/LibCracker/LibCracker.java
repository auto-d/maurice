public class LibCracker {

    public static void main(String[] args) {

        if (args.length > 1) {

            String outdir = args[0]; 

            if (!outdir.endsWith("/")) {
                
                outdir += "/";
            }

            for (int i = 1; i < args.length; i++) {

                String outfile = outdir; 
                outfile += args[i].substring(args[i].lastIndexOf("/") + 1);

                if (outfile.endsWith(".img")) {

                    outfile = outfile.substring(0, outfile.lastIndexOf("."));
                }

                outfile += ".jpg";

                ImageCracker mCracker = new ImageCracker(); 
                
                System.out.println("-----------------------------------------------------------"); 
                mCracker.crackImage(args[i], outfile); 
            }
        }
        else { System.out.println("Usage:\n  java LibCracker [output dir] [input files...]\n"); }
    }
}
