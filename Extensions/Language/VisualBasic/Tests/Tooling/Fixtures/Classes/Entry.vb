' SPDX-FileCopyrightText: VanstySanic
' SPDX-License-Identifier: MIT

Namespace App
	Public Partial NotInheritable Class Child
		Inherits BaseTypes.Parent

		Public Property Extra As Integer = Order.Mark(3)
		Public ReadOnly Property Fixed As Integer

		Public Sub New(initial As Integer)
			MyBase.New(initial)
			Fixed = Order.Mark(4)
		End Sub

		Public Overrides Function Read() As Integer
			Return MyBase.Read() + Extra + Fixed
		End Function

		Friend Shared Function Main() As Integer
			Dim child As New Child(7)
			Dim aliasReference As BaseTypes.Parent = child
			Dim empty As Child = Nothing
			If child IsNot aliasReference OrElse empty IsNot Nothing Then Return 1
			If Order.Trace <> 1234 OrElse aliasReference.Read() <> 14 OrElse aliasReference.ReadBase() <> 7 Then Return 2

			Dim previous = child
			child.Extra += ReplaceChild(child)
			If previous.Extra <> 8 OrElse child.Extra <> 3 OrElse previous Is child Then Return 3

			previous.Score = 22
			If previous.Score <> 22 OrElse child.Score = 22 Then Return 4
			previous.SetFieldByRef()
			If previous.Score <> 52 Then Return 5
			Return 0
		End Function

		Private Shared Function ReplaceChild(ByRef destination As Child) As Integer
			destination = New Child(9)
			Return 5
		End Function
	End Class
End Namespace
