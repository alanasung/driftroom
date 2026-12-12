// expect: not_allowed
import driftroom.*;
public class Reflects extends FlyerProgram {
    public void loop(Flyer me) {
        try { Class.forName("java.lang.Runtime"); } catch (ClassNotFoundException e) { }
    }
}
