// expect: not_allowed
import driftroom.*;
public class ReadsClock extends FlyerProgram {
    public void loop(Flyer me) {
        if (System.currentTimeMillis() % 2 == 0) me.push(0.1, 0, 0);
    }
}
