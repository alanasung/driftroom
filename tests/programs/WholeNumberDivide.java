// expect: exception
import driftroom.*;
public class WholeNumberDivide extends FlyerProgram {
    int calls = 0;
    public void loop(Flyer me) {
        int every = 100 / calls++; // HERE
        me.push(every, 0, 0);
    }
}
