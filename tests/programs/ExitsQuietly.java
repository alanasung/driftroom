// expect: not_allowed
import driftroom.*;
public class ExitsQuietly extends FlyerProgram {
    Runnable stop = Runtime.getRuntime()::gc;
    public void loop(Flyer me) { stop.run(); }
}
