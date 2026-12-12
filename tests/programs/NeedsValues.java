// expect: bad_constructor
import driftroom.*;
public class NeedsValues extends FlyerProgram {
    NeedsValues(int speed) { }
    public void loop(Flyer me) { }
}
