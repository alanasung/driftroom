// expect: out_of_memory
import driftroom.*;
public class OneHugeArray extends FlyerProgram {
    public void loop(Flyer me) {
        double[] a = new double[500000000]; // HERE
        me.push(a.length, 0, 0);
    }
}
