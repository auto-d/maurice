public class CMUcam2GUI 
{
    
    public static void main(String[] args)
    {
        boolean standalone = false; 
        
        if ((args.length > 0) && args[0].equals("-s")) { standalone = true; }

	MainWindow mWindow = new MainWindow(standalone);        
    }
    
}

