// expect: exception
import driftroom.*;
public class StaticStart extends FlyerProgram {
    static int[] table = new int[0];
    static int first = table[0]; // HERE
    public void loop(Flyer me) { }
}
