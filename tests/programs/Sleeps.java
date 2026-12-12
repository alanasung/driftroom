// expect: not_allowed
import driftroom.*;
public class Sleeps extends FlyerProgram {
    public void loop(Flyer me) {
        try { Thread.sleep(1000); } catch (InterruptedException e) { }
    }
}
