// expect: compile
import driftroom.*;
public class IntoInt extends FlyerProgram {
    public void loop(Flyer me) {
        int speed = me.velocity().length(); // HERE
    }
}
