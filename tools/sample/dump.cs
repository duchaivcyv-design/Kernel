// Namespace: 
public class PlayerManager : MonoBehaviour // TypeDefIndex: 1
{
    // Fields
    public LocalPlayer m_LocalPlayer; // 0x18
    public LocalPlayer GetLocalPlayer() { }
}
public class LocalPlayer // TypeDefIndex: 2
{
    public Vector3 m_vPosition; // 0x20
    public int m_iTeam; // 0x2C
    public int m_iHP; // 0x30
    public bool m_bDead; // 0x34
    public Vector3 m_vAimDir; // 0x40
}
public class Entity : MonoBehaviour // TypeDefIndex: 3
{
    public Vector3 m_vPosition; // 0x18
    public Vector3 m_vHeadPos; // 0x24
    public int m_iHP; // 0x30
    public int m_iMaxHP; // 0x34
    public int m_iTeam; // 0x38
    public string m_strName; // 0x40
    public bool m_bDead; // 0x48
    public bool m_bVisible; // 0x49
    public Animator m_Animator; // 0x50
    public Transform m_Transform; // 0x58
}
