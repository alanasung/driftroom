// expect: calls_itself_forever
import driftroom.*;
public class CallsItself extends FlyerProgram {
    double brake(double v) { return brake(v * 0.5); } // HERE
    public void loop(Flyer me) { me.push(brake(me.velocity().x), 0, 0); }
}
