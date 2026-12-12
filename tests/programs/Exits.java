// expect: not_allowed
import driftroom.*;
public class Exits extends FlyerProgram {
    public void loop(Flyer me) { System.exit(0); }
}
