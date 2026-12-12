// expect: exception
import driftroom.*;
public class LateCrash extends FlyerProgram {
    public void loop(Flyer me) {
        if (me.time() > 5) throw new IllegalStateException("lost"); // HERE
    }
}
