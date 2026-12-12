// expect: out_of_memory
import driftroom.*;
import java.util.ArrayList;
public class NeverForgets extends FlyerProgram {
    ArrayList<double[]> history = new ArrayList<>();
    public void loop(Flyer me) {
        for (int i = 0; i < 100; i++) history.add(new double[1000]); // HERE
    }
}
